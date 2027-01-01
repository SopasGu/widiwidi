#include "backend.h"

#include "paths.h"

#include <QDir>
#include <QFile>
#include <QFileSystemWatcher>
#include <QJsonArray>
#include <QJsonDocument>
#include <QProcess>
#include <QTimer>

Backend::Backend(QObject *parent) : QObject(parent) {
    // QSaveFile replaces the status file atomically. Watch its directory so
    // a rename cannot detach us after the first update.
    QDir().mkpath(paths::runtimeDir());
    auto *watcher = new QFileSystemWatcher({paths::runtimeDir()}, this);
    connect(watcher, &QFileSystemWatcher::directoryChanged, this, [this] {
        QFile file(paths::statusPath());
        if (!file.open(QIODevice::ReadOnly))
            return;
        const auto status = QJsonDocument::fromJson(file.readAll()).object();
        const auto last = status.value("last").toObject().value("text").toString();
        if (last != m_lastText) {
            m_lastText = last;
            emit statusChanged();
            enqueue({{"command", "history.list"}, {"limit", 50}, {"background", true}});
        }
        const auto revision = status.value("settingsRevision").toString();
        if (revision.isEmpty() || revision == m_settingsRevision)
            return;
        m_settingsRevision = revision;
        enqueue({{"command", "general.show"}, {"background", true}});
        if (status.value("language").toString() != m_language)
            enqueue({{"command", "language.show"}, {"background", true}});
    });

    auto *battery = new QProcess(this);
    connect(battery, &QProcess::finished, this, [this, battery](int code, QProcess::ExitStatus) {
        m_battery = code == 0;
        emit statusChanged();
        battery->deleteLater();
    });
    battery->start("omarchy-battery-present", {});
}

QString Backend::microphoneOrDefault(const QString &value) {
    return value.isEmpty() ? QString("default") : value;
}

void Backend::refresh() {
    enqueue(QJsonObject{{"command", "status"}});
    enqueue(QJsonObject{{"command", "language.show"}});
    enqueue(QJsonObject{{"command", "general.show"}});
    enqueue(QJsonObject{{"command", "audio.show"}});
    enqueue(QJsonObject{{"command", "vocab.show"}});
    enqueue(QJsonObject{{"command", "history.list"}, {"limit", 50}});
}

void Backend::setLanguage(const QString &id) { enqueue(QJsonObject{{"command", "language.set"}, {"language", id}}); }

void Backend::selectMicrophone(const QString &name) {
    enqueue(QJsonObject{{"command", "audio.select"}, {"device", name}});
}

void Backend::setFlag(const QString &key, bool value) {
    const QString command = key == "keepMicrophoneReady" ? QString("audio.set") : QString("general.set");
    enqueue(QJsonObject{{"command", command}, {"key", key}, {"value", value}});
}

void Backend::setVolume(double value) {
    enqueue(QJsonObject{{"command", "general.set"}, {"key", "soundEffectVolume"}, {"value", value}});
}

void Backend::setRetention(double seconds, bool confirm) {
    enqueue(QJsonObject{{"command", "general.set"}, {"key", "recordingPreservationPeriod"}, {"value", seconds}, {"confirm", confirm}});
}

void Backend::setLaunch(bool enabled) {
    enqueue(QJsonObject{{"command", "general.set"}, {"key", "launchAtLogin"}, {"value", enabled}});
}

void Backend::replace(const QString &from, const QString &to) {
    enqueue(QJsonObject{{"command", "vocab.replace"}, {"from", from}, {"to", to}});
}

void Backend::removeReplacement(const QString &from) {
    enqueue(QJsonObject{{"command", "vocab.remove"}, {"from", from}});
}

void Backend::preview(const QString &text) {
    enqueue(QJsonObject{{"command", "vocab.preview"}, {"text", text}});
}

void Backend::deleteHistory(const QString &id, bool confirm) {
    enqueue(QJsonObject{{"command", "history.delete"}, {"id", id}, {"confirm", confirm}});
}

void Backend::clearHistory(bool confirm) {
    enqueue(QJsonObject{{"command", "history.clear"}, {"confirm", confirm}});
}

void Backend::retryHistory(const QString &id) {
    enqueue(QJsonObject{{"command", "history.retry"}, {"id", id}});
}

void Backend::enqueue(const QJsonObject &request) {
    m_queue.append(request);
    pump();
}

void Backend::pump() {
    if (m_socket || m_queue.isEmpty())
        return;
    m_inflight = m_queue.takeFirst();
    m_buffer.clear();
    m_socket = new QLocalSocket(this);
    connect(m_socket, &QLocalSocket::connected, this, [this] {
        m_connected = true;
        emit statusChanged();
        m_socket->write(QJsonDocument(m_inflight).toJson(QJsonDocument::Compact) + '\n');
    });
    connect(m_socket, &QLocalSocket::readyRead, this, [this] {
        m_buffer += m_socket->readAll();
        const int newline = m_buffer.indexOf('\n');
        if (newline < 0)
            return;
        const QJsonObject response = QJsonDocument::fromJson(m_buffer.left(newline)).object();
        apply(m_inflight, response);
        finishRequest();
    });
    connect(m_socket, &QLocalSocket::errorOccurred, this, [this](QLocalSocket::LocalSocketError) {
        if (!m_socket || m_socket->state() == QLocalSocket::ConnectedState)
            return;
        failConnection(m_socket->errorString());
    });
    m_socket->connectToServer(paths::socketPath());
}

void Backend::finishRequest() {
    if (m_socket) {
        m_socket->disconnect(this);
        m_socket->deleteLater();
        m_socket = nullptr;
    }
    m_buffer.clear();
    QTimer::singleShot(0, this, &Backend::pump);
}

void Backend::failConnection(const QString &message) {
    if (m_socket) {
        m_socket->disconnect(this);
        m_socket->deleteLater();
        m_socket = nullptr;
    }
    m_connected = false;
    const bool quiet = qEnvironmentVariableIntValue("WIDIWIDI_NO_SERVICE") == 1;
    if (!quiet && !m_startedService) {
        m_startedService = true;
        auto *systemctl = new QProcess(this);
        connect(systemctl, &QProcess::finished, this, [this, systemctl] {
            systemctl->deleteLater();
            m_queue.prepend(m_inflight);
            QTimer::singleShot(300, this, &Backend::pump);
        });
        systemctl->start("systemctl", {"--user", "start", "widiwidi.service"});
        emit statusChanged();
        return;
    }
    m_notice = message.isEmpty() ? QString("The dictation service is not running") : message;
    m_queue.clear();
    emit noticeChanged();
    emit statusChanged();
}

void Backend::apply(const QJsonObject &request, const QJsonObject &response) {
    const QString command = request.value("command").toString();
    if (!request.value("background").toBool()) {
        m_needsConfirm = response.value("needsConfirm").toBool();
        m_wouldDelete = response.value("wouldDelete").toInt();
        m_notice = response.value("error").toString();
        emit noticeChanged();
    }
    if (!response.value("ok").toBool()) {
        if (command == "general.set" || command == "audio.set")
            enqueue({{"command", "general.show"}, {"background", true}});
        return;
    }

    if (command == "status") {
        m_settingsRevision = response.value("settingsRevision").toString();
        m_ready = response.value("ready").toBool();
        m_booting = response.value("booting").toBool();
        m_phase = response.value("phase").toString("idle");
        m_language = response.value("language").toString(m_language);
        m_activeLanguage = response.value("activeLanguage").toString();
        m_loadedPack = response.value("loadedPack").toString();
        m_microphone = microphoneOrDefault(response.value("microphone").toString());
        m_partial = response.value("partial").toString();
        m_lastText = response.value("last").toObject().value("text").toString();
        m_connected = true;
        emit statusChanged();
        emit settingsChanged();
        return;
    }
    if (command == "language.show" || command == "language.set") {
        if (response.contains("language"))
            m_language = response.value("language").toString();
        if (command == "language.set")
            enqueue({{"command", "language.show"}, {"background", true}});
        if (response.contains("options"))
            m_languages = response.value("options").toArray().toVariantList();
        emit settingsChanged();
        return;
    }
    if (command == "general.show" || command == "general.set" || command == "audio.set") {
        if (response.contains("replacements"))
            m_replacements = response.value("replacements").toArray().toVariantList();
        if (response.contains("historyEnabled"))
            m_historyEnabled = response.value("historyEnabled").toBool();
        if (response.contains("autoPasteEnabled"))
            m_autoPaste = response.value("autoPasteEnabled").toBool();
        if (response.contains("enableSoundEffects"))
            m_soundEffects = response.value("enableSoundEffects").toBool();
        if (response.contains("soundEffectVolume"))
            m_soundVolume = response.value("soundEffectVolume").toDouble();
        if (response.contains("showRecordingIndicator"))
            m_showIndicator = response.value("showRecordingIndicator").toBool();
        if (response.contains("keepMicrophoneReady"))
            m_keepMicrophoneReady = response.value("keepMicrophoneReady").toBool();
        if (response.contains("launchAtLogin"))
            m_launchAtLogin = response.value("launchAtLogin").toBool();
        if (response.contains("recordingPreservationPeriod"))
            m_retentionSeconds = response.value("recordingPreservationPeriod").toDouble();
        if (response.contains("language"))
            m_language = response.value("language").toString();
        if (response.contains("microphone"))
            m_microphone = microphoneOrDefault(response.value("microphone").toString());
        emit settingsChanged();
        return;
    }
    if (command == "audio.show" || command == "audio.select") {
        if (response.contains("microphone"))
            m_microphone = microphoneOrDefault(response.value("microphone").toString());
        if (response.contains("keepMicrophoneReady"))
            m_keepMicrophoneReady = response.value("keepMicrophoneReady").toBool();
        if (response.contains("devices"))
            m_devices = response.value("devices").toArray().toVariantList();
        if (response.contains("default"))
            m_defaultMicrophone = response.value("default").toString();
        emit settingsChanged();
        emit audioChanged();
        return;
    }
    if (command == "vocab.show" || command == "vocab.replace" || command == "vocab.remove") {
        if (response.contains("replacements"))
            m_replacements = response.value("replacements").toArray().toVariantList();
        emit settingsChanged();
        return;
    }
    if (command == "vocab.preview") {
        m_previewOutput = response.value("output").toString();
        emit previewChanged();
        return;
    }
    if (command == "history.list" || command == "history.delete" || command == "history.clear" || command == "history.retry") {
        if (response.contains("items"))
            m_history = response.value("items").toArray().toVariantList();
        emit historyChanged();
        if (command == "history.retry")
            enqueue(QJsonObject{{"command", "history.list"}, {"limit", 50}});
    }
}
