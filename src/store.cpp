#include "store.h"

#include "packs.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace {

constexpr qint64 kDefaultRetention = 2592000;

QVector<Replacement> defaultReplacements() {
    // Names this desktop's recognizer commonly splits or lowercases. These are
    // applied to the finished text. They are not acoustic hints.
    const QVector<Replacement> rules = {
        {"oh marchy", "Omarchy"},
        {"o marchy", "Omarchy"},
        {"omarchy", "Omarchy"},
        {"super whisper", "Superwhisper"},
        {"superwhisper", "Superwhisper"},
        {"wire plumber", "WirePlumber"},
        {"wireplumber", "WirePlumber"},
        {"way land", "Wayland"},
        {"wayland", "Wayland"},
        {"hyper land", "Hyprland"},
        {"hyperland", "Hyprland"},
        {"hypr land", "Hyprland"},
        {"hyprland", "Hyprland"},
    };
    return rules;
}

QJsonArray replacementsJson(const QVector<Replacement> &rules) {
    QJsonArray array;
    for (const Replacement &rule : rules) {
        array.append(QJsonObject{{"from", rule.from}, {"to", rule.to}});
    }
    return array;
}

QVector<Replacement> readReplacements(const QJsonArray &array) {
    QVector<Replacement> rules;
    for (const QJsonValue &value : array) {
        const QJsonObject object = value.toObject();
        const QString from = object.value("from").toString().trimmed();
        if (from.isEmpty() || !object.value("to").isString())
            continue;
        rules.append({from, object.value("to").toString()});
    }
    return rules;
}

void writeWav(const QString &path, const QVector<float> &pcm) {
    QSaveFile file(path);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly))
        return;
    const quint32 rate = 16000;
    const quint16 channels = 1;
    const quint16 bits = 16;
    const quint32 dataBytes = quint32(pcm.size()) * 2;
    const quint32 chunk = 36 + dataBytes;
    QByteArray header(44, '\0');
    auto put = [&](int offset, const char *bytes, int n) { memcpy(header.data() + offset, bytes, n); };
    put(0, "RIFF", 4);
    const char size[4] = {char(chunk), char(chunk >> 8), char(chunk >> 16), char(chunk >> 24)};
    put(4, size, 4);
    put(8, "WAVEfmt ", 8);
    const char sixteen[4] = {16, 0, 0, 0};
    put(16, sixteen, 4);
    const char format[4] = {1, 0, 1, 0}; // PCM, 1 channel
    put(20, format, 4);
    const char rateBytes[4] = {char(rate), char(rate >> 8), char(rate >> 16), char(rate >> 24)};
    put(24, rateBytes, 4);
    const quint32 byteRate = rate * channels * bits / 8;
    const char br[4] = {char(byteRate), char(byteRate >> 8), char(byteRate >> 16), char(byteRate >> 24)};
    put(28, br, 4);
    const char block[4] = {2, 0, 16, 0};
    put(32, block, 4);
    put(36, "data", 4);
    const char db[4] = {char(dataBytes), char(dataBytes >> 8), char(dataBytes >> 16), char(dataBytes >> 24)};
    put(40, db, 4);
    file.write(header);
    QByteArray samples;
    samples.resize(int(dataBytes));
    for (int i = 0; i < pcm.size(); ++i) {
        const float clamped = std::clamp(pcm[i], -1.f, 1.f);
        const int value = int(std::lrint(clamped * 32767.f));
        samples[i * 2] = char(value);
        samples[i * 2 + 1] = char(value >> 8);
    }
    file.write(samples);
    file.commit();
}

QVector<float> readWav(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const QByteArray bytes = file.readAll();
    if (bytes.size() < 44 || !bytes.startsWith("RIFF"))
        return {};
    const auto u16 = [&](int offset) {
        return quint16(quint8(bytes[offset]) | (quint16(quint8(bytes[offset + 1])) << 8));
    };
    const auto u32 = [&](int offset) {
        return quint32(u16(offset)) | (quint32(u16(offset + 2)) << 16);
    };
    if (u16(20) != 1 || u16(22) != 1 || u16(34) != 16 || u32(24) != 16000)
        return {};
    int data = 12;
    while (data + 8 <= bytes.size()) {
        const quint32 size = u32(data + 4);
        if (bytes.mid(data, 4) == "data") {
            QVector<float> pcm;
            const int start = data + 8;
            const int end = int(std::min(bytes.size(), qsizetype(start) + qsizetype(size)));
            pcm.reserve((end - start) / 2);
            for (int i = start; i + 1 < end; i += 2) {
                const qint16 sample = qint16(quint8(bytes[i]) | (quint16(quint8(bytes[i + 1])) << 8));
                pcm.append(sample / 32768.f);
            }
            return pcm;
        }
        data += 8 + int(size);
    }
    return {};
}

} // namespace

Store::Store(QString configDir, QString dataDir) : m_configDir(std::move(configDir)), m_dataDir(std::move(dataDir)) {
    QDir().mkpath(m_configDir);
    QDir().mkpath(m_dataDir);
    QDir().mkpath(modelsDir());
    QDir().mkpath(m_dataDir + "/audio");
    load();
}

void Store::load() {
    m_settings = Settings();
    m_settings.replacements = defaultReplacements();
    QFile settingsFile(m_configDir + "/settings.json");
    if (settingsFile.open(QIODevice::ReadOnly)) {
        const QJsonObject object = QJsonDocument::fromJson(settingsFile.readAll()).object();
        if (object.contains("language"))
            m_settings.language = object.value("language").toString("auto");
        if (object.contains("microphone"))
            m_settings.microphone = object.value("microphone").toString();
        if (object.contains("keepMicrophoneReady"))
            m_settings.keepMicrophoneReady = object.value("keepMicrophoneReady").toBool();
        if (object.contains("autoPasteEnabled"))
            m_settings.autoPaste = object.value("autoPasteEnabled").toBool(true);
        if (object.contains("enableSoundEffects"))
            m_settings.soundEffects = object.value("enableSoundEffects").toBool(true);
        if (object.contains("soundEffectVolume"))
            m_settings.soundVolume = object.value("soundEffectVolume").toDouble(0.7);
        if (object.contains("showRecordingIndicator"))
            m_settings.showIndicator = object.value("showRecordingIndicator").toBool(true);
        if (object.contains("recordingPreservationPeriod"))
            m_settings.retentionSeconds = qint64(object.value("recordingPreservationPeriod").toDouble(kDefaultRetention));
        if (object.contains("replacements"))
            m_settings.replacements = readReplacements(object.value("replacements").toArray());
    } else {
        saveSettings();
    }

    QFile historyFile(m_dataDir + "/history.json");
    if (historyFile.open(QIODevice::ReadOnly)) {
        for (const QJsonValue &value : QJsonDocument::fromJson(historyFile.readAll()).array()) {
            const QJsonObject object = value.toObject();
            HistoryItem item;
            item.id = object.value("id").toString();
            item.text = object.value("text").toString();
            item.language = object.value("language").toString();
            item.pack = object.value("pack").toString();
            item.error = object.value("error").toString();
            item.failed = object.value("failed").toBool();
            item.createdAtMs = qint64(object.value("createdAt").toDouble());
            item.hasAudio = object.value("hasAudio").toBool() && QFile::exists(audioPath(item.id));
            if (!item.id.isEmpty())
                m_history.append(item);
        }
    }
    prune();
}

bool Store::writeAtomic(const QString &path, const QJsonDocument &document) const {
    QSaveFile file(path);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    const QByteArray bytes = document.toJson(QJsonDocument::Indented);
    return file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner)
           && file.write(bytes) == bytes.size() && file.commit();
}

bool Store::saveSettings() const {
    QJsonObject object{
        {"language", m_settings.language},
        {"microphone", m_settings.microphone},
        {"keepMicrophoneReady", m_settings.keepMicrophoneReady},
        {"autoPasteEnabled", m_settings.autoPaste},
        {"enableSoundEffects", m_settings.soundEffects},
        {"soundEffectVolume", m_settings.soundVolume},
        {"showRecordingIndicator", m_settings.showIndicator},
        {"recordingPreservationPeriod", double(m_settings.retentionSeconds)},
        {"replacements", replacementsJson(m_settings.replacements)},
    };
    return writeAtomic(m_configDir + "/settings.json", QJsonDocument(object));
}

bool Store::saveHistory() const {
    QJsonArray array;
    for (const HistoryItem &item : m_history) {
        array.append(QJsonObject{
            {"id", item.id},
            {"text", item.text},
            {"language", item.language},
            {"pack", item.pack},
            {"error", item.error},
            {"failed", item.failed},
            {"createdAt", double(item.createdAtMs)},
            {"hasAudio", item.hasAudio},
        });
    }
    return writeAtomic(m_dataDir + "/history.json", QJsonDocument(array));
}

QString Store::commitSettings(const Settings &previous) {
    if (saveSettings())
        return {};
    m_settings = previous;
    return "Could not save settings";
}

QString Store::setLanguage(const QString &id) {
    const QString trimmed = id.trimmed();
    if (!knownLanguage(trimmed))
        return QString("Unknown language: %1").arg(trimmed);
    const Settings previous = m_settings;
    m_settings.language = trimmed.compare("auto", Qt::CaseInsensitive) == 0 ? QString("auto") : trimmed;
    return commitSettings(previous);
}

QString Store::setMicrophone(const QString &id) {
    const QString trimmed = id.trimmed();
    if (trimmed.contains('\n') || trimmed.contains('\0'))
        return "Invalid microphone";
    const Settings previous = m_settings;
    m_settings.microphone = trimmed.compare("default", Qt::CaseInsensitive) == 0 ? QString() : trimmed;
    return commitSettings(previous);
}

QString Store::setBool(const QString &key, bool value) {
    const Settings previous = m_settings;
    if (key == "keepMicrophoneReady")
        m_settings.keepMicrophoneReady = value;
    else if (key == "autoPasteEnabled")
        m_settings.autoPaste = value;
    else if (key == "enableSoundEffects")
        m_settings.soundEffects = value;
    else if (key == "showRecordingIndicator")
        m_settings.showIndicator = value;
    else
        return QString("Unknown setting: %1").arg(key);
    return commitSettings(previous);
}

QString Store::setVolume(double value) {
    if (!(value >= 0.0 && value <= 1.0))
        return "Sound volume must be between 0 and 1";
    const Settings previous = m_settings;
    m_settings.soundVolume = value;
    return commitSettings(previous);
}

int Store::expiredCount(qint64 retentionSeconds) const {
    if (retentionSeconds <= 0)
        return 0;
    const qint64 cutoff = QDateTime::currentMSecsSinceEpoch() - retentionSeconds * 1000;
    int count = 0;
    for (const HistoryItem &item : m_history)
        if (item.createdAtMs < cutoff)
            ++count;
    return count;
}

QString Store::setRetention(qint64 seconds, bool confirm, int *wouldDelete) {
    if (seconds < 0)
        return "Retention must be zero or more seconds";
    const int doomed = expiredCount(seconds);
    if (wouldDelete)
        *wouldDelete = doomed;
    if (doomed > 0 && !confirm)
        return QString("Refusing to shorten history retention without --confirm (%1 would be deleted)").arg(doomed);
    const Settings previous = m_settings;
    m_settings.retentionSeconds = seconds;
    if (const QString problem = commitSettings(previous); !problem.isEmpty())
        return problem;
    prune();
    return {};
}

QString Store::replace(const QString &from, const QString &to) {
    const QString source = from.trimmed();
    if (source.isEmpty())
        return "A replacement needs the phrase it matches";
    if (source.size() > 200 || to.size() > 200)
        return "A replacement phrase is limited to 200 characters";
    const Settings previous = m_settings;
    for (Replacement &rule : m_settings.replacements) {
        if (rule.from.compare(source, Qt::CaseInsensitive) == 0) {
            rule.from = source;
            rule.to = to;
            return commitSettings(previous);
        }
    }
    m_settings.replacements.append({source, to});
    return commitSettings(previous);
}

QString Store::removeReplacement(const QString &from) {
    const QString source = from.trimmed();
    const Settings previous = m_settings;
    const auto it = std::remove_if(m_settings.replacements.begin(), m_settings.replacements.end(), [&](const Replacement &rule) {
        return rule.from.compare(source, Qt::CaseInsensitive) == 0;
    });
    if (it == m_settings.replacements.end())
        return QString("No replacement for \"%1\"").arg(source);
    m_settings.replacements.erase(it, m_settings.replacements.end());
    return commitSettings(previous);
}

QString Store::apply(const QString &text, const QVector<Replacement> &rules, QJsonArray *changes) {
    QVector<Replacement> ordered = rules;
    std::sort(ordered.begin(), ordered.end(), [](const Replacement &a, const Replacement &b) {
        return a.from.size() > b.from.size();
    });

    struct Hit {
        int start = 0;
        int length = 0;
        QString to;
        QString from;
    };
    QVector<Hit> hits;
    for (const Replacement &rule : ordered) {
        const QRegularExpression expression("(?i)\\b" + QRegularExpression::escape(rule.from) + "\\b",
                                            QRegularExpression::UseUnicodePropertiesOption);
        if (!expression.isValid())
            continue;
        for (auto match = expression.globalMatch(text); match.hasNext();) {
            const QRegularExpressionMatch found = match.next();
            const int start = int(found.capturedStart());
            const int length = int(found.capturedLength());
            bool overlap = false;
            for (const Hit &hit : hits) {
                if (start < hit.start + hit.length && start + length > hit.start)
                    overlap = true;
            }
            if (!overlap)
                hits.append({start, length, rule.to, found.captured()});
        }
    }
    std::sort(hits.begin(), hits.end(), [](const Hit &a, const Hit &b) { return a.start > b.start; });
    QString output = text;
    for (const Hit &hit : hits) {
        output.replace(hit.start, hit.length, hit.to);
        if (changes)
            changes->prepend(QJsonObject{{"from", hit.from}, {"to", hit.to}, {"start", hit.start}});
    }
    return output;
}

PreviewResult Store::preview(const QString &text) const {
    PreviewResult result;
    result.output = apply(text, m_settings.replacements, &result.changes);
    return result;
}

QVector<HistoryItem> Store::history(int limit, int offset) const {
    if (limit < 1)
        limit = 1;
    if (limit > 500)
        limit = 500;
    if (offset < 0)
        offset = 0;
    return m_history.mid(offset, limit);
}

QString Store::audioPath(const QString &id) const { return m_dataDir + "/audio/" + id + ".wav"; }

void Store::prune() {
    if (m_settings.retentionSeconds <= 0)
        return;
    const qint64 cutoff = QDateTime::currentMSecsSinceEpoch() - m_settings.retentionSeconds * 1000;
    bool changed = false;
    for (int i = m_history.size() - 1; i >= 0; --i) {
        if (m_history[i].createdAtMs >= cutoff)
            continue;
        QFile::remove(audioPath(m_history[i].id));
        m_history.removeAt(i);
        changed = true;
    }
    if (changed)
        saveHistory();
}

QString Store::deleteHistory(const QString &id, bool confirm) {
    if (!confirm)
        return "Refusing to delete history without --confirm";
    for (int i = 0; i < m_history.size(); ++i) {
        if (m_history[i].id != id)
            continue;
        if (QFile::exists(audioPath(id)) && !QFile::remove(audioPath(id)))
            return "Could not remove saved audio";
        const HistoryItem removed = m_history.takeAt(i);
        if (!saveHistory()) {
            m_history.insert(i, removed);
            return "Could not save history";
        }
        return {};
    }
    return QString("No dictation %1").arg(id);
}

QString Store::clearHistory(bool confirm, int *wouldDelete) {
    if (wouldDelete)
        *wouldDelete = m_history.size();
    if (!confirm)
        return "Refusing to delete history without --confirm";
    for (const HistoryItem &item : m_history) {
        if (QFile::exists(audioPath(item.id)) && !QFile::remove(audioPath(item.id)))
            return "Could not remove saved audio";
    }
    const auto previous = m_history;
    m_history.clear();
    if (!saveHistory()) {
        m_history = previous;
        return "Could not save history";
    }
    return {};
}

HistoryItem Store::addHistory(HistoryItem item, const QVector<float> *pcm) {
    if (item.id.isEmpty())
        item.id = QString::number(QDateTime::currentMSecsSinceEpoch());
    if (item.createdAtMs == 0)
        item.createdAtMs = QDateTime::currentMSecsSinceEpoch();
    if (pcm && !pcm->isEmpty()) {
        writeWav(audioPath(item.id), *pcm);
        item.hasAudio = QFile::exists(audioPath(item.id));
    }
    m_history.prepend(item);
    saveHistory();
    prune();
    return item;
}

HistoryItem Store::historyItem(const QString &id) const {
    for (const HistoryItem &item : m_history)
        if (item.id == id)
            return item;
    return {};
}

QString Store::updateHistoryText(const QString &id, const QString &text, const QString &language, const QString &pack) {
    for (HistoryItem &item : m_history) {
        if (item.id != id)
            continue;
        item.text = text;
        item.language = language;
        item.pack = pack;
        item.failed = false;
        item.error.clear();
        if (item.hasAudio && QFile::remove(audioPath(item.id)))
            item.hasAudio = false;
        saveHistory();
        return {};
    }
    return QString("No dictation %1").arg(id);
}

QVector<float> Store::loadAudio(const QString &id) const { return readWav(audioPath(id)); }

QJsonObject Store::settingsJson() const {
    return QJsonObject{
        {"language", m_settings.language},
        {"microphone", m_settings.microphone},
        {"keepMicrophoneReady", m_settings.keepMicrophoneReady},
        {"autoPasteEnabled", m_settings.autoPaste},
        {"enableSoundEffects", m_settings.soundEffects},
        {"soundEffectVolume", m_settings.soundVolume},
        {"showRecordingIndicator", m_settings.showIndicator},
        {"recordingPreservationPeriod", double(m_settings.retentionSeconds)},
        {"replacements", replacementsJson(m_settings.replacements)},
    };
}

QJsonObject Store::historyJson(int limit, int offset) const {
    QJsonArray items;
    for (const HistoryItem &item : history(limit, offset)) {
        items.append(QJsonObject{
            {"id", item.id},
            {"text", item.text},
            {"language", item.language},
            {"pack", item.pack},
            {"error", item.error},
            {"failed", item.failed},
            {"createdAt", double(item.createdAtMs)},
            {"hasAudio", item.hasAudio},
        });
    }
    return QJsonObject{{"items", items}, {"total", m_history.size()}, {"limit", limit}, {"offset", offset}};
}
