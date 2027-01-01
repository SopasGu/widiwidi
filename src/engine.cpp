#include "engine.h"

#include "packs.h"
#include "paths.h"

#include "tinyasr.h"
#include "tinylid.h"

#include <QCoreApplication>
#include <QDir>
#include <QCryptographicHash>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QTimer>
#include <QUuid>

#include <zlib.h>

#include <cstdio>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <thread>

namespace {

constexpr const char *kCommit = TINYASR_COMMIT;
constexpr const char *kModelHost = "https://huggingface.co/TelegramMessenger/TinyASR/resolve/" MODEL_COMMIT "/models/";

bool verifiedDownload(const QString &path, const QString &name) {
    QFile checksums(":/models.sha256");
    QFile file(path);
    if (!checksums.open(QIODevice::ReadOnly) || !file.open(QIODevice::ReadOnly))
        return false;
    while (!checksums.atEnd()) {
        const QByteArray line = checksums.readLine().trimmed();
        if (line.mid(64) != "  " + name.toUtf8())
            continue;
        QCryptographicHash hash(QCryptographicHash::Sha256);
        return hash.addData(&file) && hash.result().toHex() == line.left(64);
    }
    return false;
}

double monotonicSeconds() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

QString joinWords(const QString &existing, const QJsonArray &words) {
    QString out = existing;
    for (const QJsonValue &value : words) {
        const QJsonObject word = value.toObject();
        const QString text = word.value("text").toString();
        if (text.isEmpty())
            continue;
        if (text == "\n" || text == "\n\n") {
            out += text;
            continue;
        }
        const bool join = word.value("join").toBool(false);
        if (!out.isEmpty() && !join && !out.endsWith('\n') && !out.endsWith(' '))
            out += QLatin1Char(' ');
        out += text;
    }
    return out;
}

void say(const QString &body) {
    fprintf(stderr, "%s\n", qPrintable(body));
    fflush(stderr);
    QProcess::startDetached("omarchy-notification-send", {"-g", "", "Widiwidi", body, "-t", "12000"});
}

bool gunzipFile(const QString &source, const QString &dest, QString *error) {
    gzFile input = gzopen(source.toUtf8().constData(), "rb");
    if (!input) {
        *error = QString("Could not open %1").arg(source);
        return false;
    }
    QSaveFile output(dest);
    output.setDirectWriteFallback(false);
    if (!output.open(QIODevice::WriteOnly)) {
        gzclose(input);
        *error = QString("Could not write %1").arg(dest);
        return false;
    }
    char buffer[1 << 16];
    int read = 0;
    while ((read = gzread(input, buffer, sizeof buffer)) > 0)
        output.write(buffer, read);
    const int closeResult = gzclose(input);
    if (read < 0 || closeResult != Z_OK || !output.commit() || QFileInfo(dest).size() < 1000) {
        QFile::remove(dest);
        *error = QString("Could not decompress %1").arg(source);
        return false;
    }
    QFile::remove(source);
    return true;
}

void writeTone(const QString &path, int frequency, double seconds) {
    const int rate = 16000;
    const int count = int(rate * seconds);
    QVector<float> tone(count);
    for (int i = 0; i < count; ++i) {
        const float envelope = std::min(1.f, std::min(i / 200.f, (count - i) / 400.f));
        tone[i] = 0.35f * envelope * std::sin(2.f * 3.14159265f * frequency * i / rate);
    }
    QSaveFile file(path);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly))
        return;
    const quint32 dataBytes = quint32(count) * 2;
    const quint32 chunk = 36 + dataBytes;
    QByteArray header(44, '\0');
    memcpy(header.data(), "RIFF", 4);
    header[4] = char(chunk);
    header[5] = char(chunk >> 8);
    header[6] = char(chunk >> 16);
    header[7] = char(chunk >> 24);
    memcpy(header.data() + 8, "WAVEfmt ", 8);
    header[16] = 16;
    header[20] = 1;
    header[22] = 1;
    header[24] = char(rate);
    header[25] = char(rate >> 8);
    header[26] = char(rate >> 16);
    header[27] = char(rate >> 24);
    const quint32 byteRate = quint32(rate) * 2;
    header[28] = char(byteRate);
    header[29] = char(byteRate >> 8);
    header[30] = char(byteRate >> 16);
    header[31] = char(byteRate >> 24);
    memcpy(header.data() + 36, "data", 4);
    header[32] = 2;
    header[34] = 16;
    header[40] = char(dataBytes);
    header[41] = char(dataBytes >> 8);
    header[42] = char(dataBytes >> 16);
    header[43] = char(dataBytes >> 24);
    file.write(header);
    QByteArray samples(int(dataBytes), '\0');
    for (int i = 0; i < count; ++i) {
        const int value = int(std::lrint(std::clamp(tone[i], -1.f, 1.f) * 32767.f));
        samples[i * 2] = char(value);
        samples[i * 2 + 1] = char(value >> 8);
    }
    file.write(samples);
    file.commit();
}

QVector<float> readCommandPcm(const QString &path, QString *error) {
    QProcess ffmpeg;
    ffmpeg.start("ffmpeg", {"-hide_banner", "-loglevel", "error", "-i", path, "-f", "f32le", "-ac", "1", "-ar", "16000", "-"});
    if (!ffmpeg.waitForFinished(120000) || ffmpeg.exitCode() != 0) {
        *error = QString("Could not read %1").arg(path);
        const QString detail = QString::fromUtf8(ffmpeg.readAllStandardError()).trimmed();
        if (!detail.isEmpty())
            *error += ": " + detail;
        return {};
    }
    const QByteArray raw = ffmpeg.readAllStandardOutput();
    QVector<float> pcm(raw.size() / 4);
    memcpy(pcm.data(), raw.constData(), size_t(pcm.size()) * sizeof(float));
    return pcm;
}

} // namespace

QJsonObject Engine::runtimeLibrary() {
    const uint32_t version = tinyasr_version();
    return QJsonObject{{"linked", version > 0}, {"version", int(version)}, {"commit", kCommit}, {"device", "cpu"}};
}

QJsonObject Engine::englishPack(const QString &modelsDir) {
    const QString path = modelsDir + "/en-ru-uk.tzf";
    const qint64 bytes = QFileInfo(path).size();
    return QJsonObject{{"id", "en-ru-uk"}, {"installed", bytes > 1000000}, {"path", path}, {"bytes", double(bytes)}};
}

Engine::Engine(Store *store, QObject *parent) : QObject(parent), m_store(store) {
    QDir().mkpath(paths::runtimeDir());
    m_settingsRevision = QUuid::createUuid().toString();
    rememberLast();
    auto *expiry = new QTimer(this);
    connect(expiry, &QTimer::timeout, this, [this] {
        const int before = m_store->historyCount();
        m_store->prune();
        if (before != m_store->historyCount())
            refreshHistory();
    });
    expiry->start(60000);
}

Engine::~Engine() {
    endSession();
    unloadPack();
    freeLid();
    closeMic();
    hideIndicator();
}

void Engine::boot() {
    m_booting = true;
    m_download = "en-ru-uk";
    publish();
    QString error;
    const QString announcement =
        "Downloading the English speech pack (en-ru-uk, about 32 MiB), spoken-language identification (about 4 MiB), "
        "and the voice activity model. Other language packs stay uninstalled until that language is chosen.";
    const bool needEnglish = QFileInfo(m_store->modelsDir() + "/en-ru-uk.tzf").size() < 1000000
                             || QFileInfo(m_store->modelsDir() + "/tinylid.bin").size() < 1000
                             || QFileInfo(m_store->modelsDir() + "/silero_vad.onnx").size() < 1000;
    if (needEnglish && qEnvironmentVariableIntValue("WIDIWIDI_NO_DOWNLOAD") != 1)
        say(announcement);
    if (!ensureFile("en-ru-uk.tzf", "en-ru-uk.tzf.gz", {}, &error)
        || !ensureFile("tinylid.bin", "tinylid.bin.gz", {}, &error)
        || !ensureFile("silero_vad.onnx", "silero_vad.onnx.gz", {}, &error) || !loadLid(&error)
        || !loadPack("en-ru-uk", &error)) {
        m_ready = false;
        m_error = error;
        m_download.clear();
        m_booting = false;
        publish();
        return;
    }
    m_ready = true;
    m_error.clear();
    m_download.clear();
    m_booting = false;
    publish();
    applyCapturePolicy();
}

bool Engine::ensureFile(const QString &finalName, const QString &gzName, const QString &announcement, QString *error) {
    const QString finalPath = m_store->modelsDir() + "/" + finalName;
    if (QFileInfo(finalPath).size() > 1000)
        return true;
    if (qEnvironmentVariableIntValue("WIDIWIDI_NO_DOWNLOAD") == 1) {
        *error = QString("%1 is not installed").arg(finalName);
        return false;
    }
    if (!announcement.isEmpty() && !m_announced.contains(announcement)) {
        m_announced.insert(announcement);
        say(announcement);
    }
    QDir().mkpath(m_store->modelsDir());
    const QString gzPath = finalPath + ".partial.gz";
    QProcess curl;
    // Keep status queries responsive. The service serializes mutations while
    // this request is in flight, including during startup.
    QEventLoop loop;
    connect(&curl, &QProcess::finished, &loop, &QEventLoop::quit);
    connect(&curl, &QProcess::errorOccurred, &loop, &QEventLoop::quit);
    QTimer::singleShot(540000, &loop, &QEventLoop::quit);
    curl.start("curl", {"-fsSL", "--retry", "3", "-o", gzPath, QString(kModelHost) + gzName});
    if (curl.state() != QProcess::NotRunning)
        loop.exec();
    if (curl.state() != QProcess::NotRunning || curl.error() == QProcess::FailedToStart
        || curl.exitStatus() != QProcess::NormalExit || curl.exitCode() != 0) {
        curl.kill();
        curl.waitForFinished(1000);
        *error = QString("Download failed for %1").arg(gzName);
        const QString detail = QString::fromUtf8(curl.readAllStandardError()).trimmed();
        if (!detail.isEmpty())
            *error += ": " + detail;
        QFile::remove(gzPath);
        return false;
    }
    if (!verifiedDownload(gzPath, gzName)) {
        QFile::remove(gzPath);
        *error = QString("Checksum mismatch for %1").arg(gzName);
        return false;
    }
    return gunzipFile(gzPath, finalPath, error);
}

QString Engine::selectLanguage(const QString &language) {
    if (m_recording)
        return "Stop recording before changing language";
    const QString problem = ensureLanguage(language);
    if (!problem.isEmpty())
        return problem;
    const QString result = m_store->setLanguage(language);
    publish();
    return result;
}

QString Engine::ensureLanguage(const QString &language) {
    if (m_booting)
        return QString("Widiwidi is still starting");
    if (language.compare("auto", Qt::CaseInsensitive) == 0)
        return {};
    const QString pack = packForLanguage(language);
    if (pack.isEmpty())
        return QString("Unknown language: %1").arg(language);
    QString error;
    const QString announcement =
        QString("Downloading the %1 speech pack (about 35 MiB) for %2.").arg(pack, language);
    m_download = pack;
    publish();
    const bool ok = ensureFile(pack + ".tzf", pack + ".tzf.gz", announcement, &error) && loadPack(pack, &error);
    m_download.clear();
    publish();
    return ok ? QString() : error;
}

bool Engine::loadPack(const QString &id, QString *error) {
    if (m_models && m_loadedPack == id)
        return true;
    char reason[512] = {};
    const QByteArray model = (m_store->modelsDir() + "/" + id + ".tzf").toUtf8();
    const QByteArray vad = (m_store->modelsDir() + "/silero_vad.onnx").toUtf8();
    auto *models = tinyasr_load_file(model.constData(), vad.constData(), reason, sizeof reason);
    if (!models) {
        *error = QString("Could not load %1: %2").arg(id, QString::fromUtf8(reason));
        return false;
    }
    const int threads = std::max(1, std::min(4, int(std::thread::hardware_concurrency())));
    unloadPack();
    m_models = models;
    tinyasr_set_threads(m_models, uint32_t(threads));
    m_loadedPack = id;
    m_loadedLanguages.clear();
    const uint32_t count = tinyasr_lang_count(m_models);
    for (uint32_t i = 0; i < count; ++i)
        m_loadedLanguages << QString::fromUtf8(tinyasr_lang(m_models, i));
    return true;
}

bool Engine::loadLid(QString *error) {
    if (m_lid)
        return true;
    QFile model(m_store->modelsDir() + "/tinylid.bin");
    QFile vad(m_store->modelsDir() + "/silero_vad.onnx");
    if (!model.open(QIODevice::ReadOnly) || !vad.open(QIODevice::ReadOnly)) {
        *error = "Spoken language identification is not installed";
        return false;
    }
    const QByteArray modelBytes = model.readAll();
    const QByteArray vadBytes = vad.readAll();
    m_lid = tinylid_load(reinterpret_cast<const uint8_t *>(modelBytes.constData()), size_t(modelBytes.size()));
    if (!m_lid || tinylid_set_vad(m_lid, reinterpret_cast<const uint8_t *>(vadBytes.constData()), size_t(vadBytes.size())) != 0) {
        freeLid();
        *error = "Could not load spoken language identification";
        return false;
    }
    const int threads = std::max(1, std::min(4, int(std::thread::hardware_concurrency())));
    tinylid_set_threads(m_lid, uint32_t(threads));
    return true;
}

void Engine::unloadPack() {
    endSession();
    if (m_models)
        tinyasr_free(m_models);
    m_models = nullptr;
    m_loadedPack.clear();
    m_loadedLanguages.clear();
}

void Engine::freeLid() {
    if (m_lid)
        tinylid_free(m_lid);
    m_lid = nullptr;
}

QString Engine::modelLanguage(const QString &requested) const {
    QStringList tries{requested};
    if (requested.contains('-'))
        tries << requested.section('-', 0, 0);
    if (requested.compare("nb", Qt::CaseInsensitive) == 0 || requested.compare("nn", Qt::CaseInsensitive) == 0)
        tries << "no";
    for (const QString &candidate : tries) {
        for (const QString &have : m_loadedLanguages)
            if (have.compare(candidate, Qt::CaseInsensitive) == 0)
                return have;
    }
    return requested;
}

void Engine::applyCapturePolicy() {
    if (m_recording)
        return;
    if (m_store->settings().keepMicrophoneReady)
        openMic(m_store->settings().microphone);
    else
        closeMic();
}

bool Engine::openMic(const QString &device) {
    if (m_recorder && m_openDevice == device && m_recorder->state() == QProcess::Running)
        return true;
    closeMic();
    m_recorder = new QProcess(this);
    QStringList arguments{"--rate=16000", "--channels=1", "--format=float32le", "--raw", "--latency-msec=40"};
    if (!device.isEmpty())
        arguments << "--device=" + device;
    connect(m_recorder, &QProcess::readyReadStandardOutput, this, &Engine::onAudio);
    m_recorder->start("parecord", arguments);
    if (!m_recorder->waitForStarted(2000)) {
        recorderFailed();
        return false;
    }
    m_openDevice = device;
    connect(m_recorder, &QProcess::finished, this, &Engine::recorderFailed);
    connect(m_recorder, &QProcess::errorOccurred, this, &Engine::recorderFailed);
    return true;
}

void Engine::recorderFailed() {
    if (!m_recorder)
        return;
    const bool interrupted = m_recording;
    m_recording = false;
    closeMic();
    endSession();
    hideIndicator();
    m_committed.clear();
    m_partial.clear();
    m_error = "Microphone unavailable. Check your input device and parecord.";
    if (interrupted && !m_pcm.isEmpty())
        failTake(m_error);
    else
        publish();
    say(m_error);
}

void Engine::closeMic() {
    if (!m_recorder)
        return;
    m_recorder->disconnect(this);
    m_recorder->kill();
    m_recorder->waitForFinished(1000);
    m_recorder->deleteLater();
    m_recorder = nullptr;
    m_openDevice.clear();
    m_leftover.clear();
}

void Engine::onAudio() {
    if (!m_recorder)
        return;
    m_leftover += m_recorder->readAllStandardOutput();
    const int samples = m_leftover.size() / int(sizeof(float));
    if (samples <= 0)
        return;
    QVector<float> chunk(samples);
    memcpy(chunk.data(), m_leftover.constData(), size_t(samples) * sizeof(float));
    m_leftover.remove(0, samples * int(sizeof(float)));
    if (!m_recording)
        return;
    m_pcm += chunk;
    if (m_session)
        pushStream(chunk.constData(), chunk.size());
    else if (!m_detected && m_store->settings().language == "auto" && m_pcm.size() >= 16000 && m_loadedPack == "en-ru-uk") {
        m_detected = true;
        const QString heard = detectLanguage(trimSilence(m_pcm));
        if (packForLanguage(heard) == "en-ru-uk")
            beginSession(modelLanguage(heard));
    }
    if (m_pcm.size() > 16000 * 60 * 10)
        stop();
}

void Engine::beginSession(const QString &language) {
    endSession();
    if (!m_models)
        return;
    char reason[512] = {};
    // Vocabulary is applied to the finished text. The context API would bias
    // the recognizer, which this product does not do.
    m_session = tinyasr_session_new(m_models, language.toUtf8().constData(), monotonicSeconds, 4, 0, reason, sizeof reason);
    if (!m_session) {
        m_error = QString::fromUtf8(reason);
        return;
    }
    m_activeLanguage = language;
    if (!m_pcm.isEmpty())
        pushStream(m_pcm.constData(), m_pcm.size());
}

void Engine::endSession() {
    if (!m_session)
        return;
    tinyasr_session_finish(m_session);
    tinyasr_session_free(m_session);
    m_session = nullptr;
}

void Engine::pushStream(const float *pcm, int samples) {
    if (!m_session || samples <= 0)
        return;
    const char *events = tinyasr_session_push(m_session, pcm, size_t(samples));
    if (!events)
        return;
    const QJsonArray list = QJsonDocument::fromJson(QByteArray(events)).array();
    bool partial = false;
    for (const QJsonValue &value : list) {
        const QJsonObject event = value.toObject();
        const QString type = event.value("type").toString();
        if (type == "commit")
            m_committed = joinWords(m_committed, event.value("words").toArray());
        else if (type == "partial") {
            m_partial = joinWords(joinWords({}, event.value("open").toArray()), event.value("tail").toArray());
            partial = true;
        }
    }
    if (partial || !m_committed.isEmpty())
        notePartial(indicatorText());
}

QString Engine::indicatorText() const {
    QString text = m_committed;
    if (!m_partial.isEmpty()) {
        if (!text.isEmpty() && !text.endsWith(' ') && !text.endsWith('\n'))
            text += QLatin1Char(' ');
        text += m_partial;
    }
    return Store::apply(text.trimmed(), m_store->settings().replacements, nullptr);
}

void Engine::notePartial(const QString &text) {
    Q_UNUSED(text);
    if (!m_partialClock.isValid() || m_partialClock.elapsed() > 150) {
        m_partialClock.restart();
        publish();
        writeIndicator();
    }
}

QVector<float> Engine::trimSilence(const QVector<float> &pcm) const {
    if (!m_lid || pcm.isEmpty())
        return pcm;
    QVector<float> speech(pcm.size());
    const int64_t written = tinylid_speech(m_lid, pcm.constData(), size_t(pcm.size()), speech.data());
    if (written <= 0)
        return {};
    speech.resize(int(written));
    return speech;
}

QString Engine::detectLanguage(const QVector<float> &pcm) const {
    if (!m_lid || pcm.size() < 1600)
        return "en";
    char language[32] = {};
    float probability = 0;
    const QByteArray candidates = tinylidCandidates().toUtf8();
    const int result = tinylid_detect(m_lid, pcm.constData(), size_t(pcm.size()), candidates.constData(), language,
                                       sizeof language, &probability);
    if (result != 1 || language[0] == '\0')
        return "en";
    const QString code = QString::fromUtf8(language);
    return packForLanguage(code).isEmpty() ? QString("en") : code;
}

QString Engine::secondPass(const QVector<float> &pcm, const QString &language, QString *error) {
    char reason[512] = {};
    const QString code = modelLanguage(language);
    tinyasr_file *file = tinyasr_file_new(m_models, code.toUtf8().constData(), 4, reason, sizeof reason);
    if (!file) {
        *error = QString::fromUtf8(reason);
        return {};
    }
    const int chunk = 16000;
    for (int offset = 0; offset < pcm.size(); offset += chunk)
        tinyasr_file_push(file, pcm.constData() + offset, size_t(std::min(qsizetype(chunk), pcm.size() - offset)));
    tinyasr_file_finish(file);
    QString text;
    while (const char *piece = tinyasr_file_next(file))
        text = joinWords(text, QJsonDocument::fromJson(QByteArray(piece)).array());
    tinyasr_file_free(file);
    m_activeLanguage = code;
    return text.trimmed();
}

void Engine::playCue(bool starting) {
    if (!m_store->settings().soundEffects)
        return;
    QDir().mkpath(paths::runtimeDir());
    const QString path = paths::runtimeDir() + (starting ? "/start.wav" : "/stop.wav");
    if (!QFile::exists(path))
        writeTone(path, starting ? 880 : 494, 0.09);
    const QString volume = QString::number(m_store->settings().soundVolume, 'f', 2);
    if (!QProcess::startDetached("pw-play", {"--volume", volume, path}))
        QProcess::startDetached("paplay", {path});
}

void Engine::showIndicator() {
    if (!m_store->settings().showIndicator || m_indicator)
        return;
    m_indicator = new QProcess(this);
    m_indicator->start(QCoreApplication::applicationFilePath(), {"indicator"});
    writeIndicator();
}

void Engine::writeIndicator() {
    if (!m_indicator)
        return;
    const QJsonObject line{{"phase", m_recording ? "recording" : "idle"}, {"text", indicatorText()}};
    m_indicator->write(QJsonDocument(line).toJson(QJsonDocument::Compact) + '\n');
}

void Engine::hideIndicator() {
    if (!m_indicator)
        return;
    writeIndicator();
    m_indicator->closeWriteChannel();
    m_indicator->waitForFinished(500);
    m_indicator->deleteLater();
    m_indicator = nullptr;
}

QJsonObject Engine::start(const QString &device) {
    if (!m_ready)
        return fail(m_error.isEmpty() ? QString("Widiwidi is not ready") : m_error);
    if (m_recording)
        return statusJson();
    const QString microphone = device.isEmpty() ? m_store->settings().microphone : device;
    const QString language = m_store->settings().language;
    if (language != "auto") {
        const QString error = ensureLanguage(language);
        if (!error.isEmpty())
            return fail(error);
    }
    if (!openMic(microphone))
        return fail(m_error);
    m_detected = false;
    m_pcm.clear();
    m_committed.clear();
    m_partial.clear();
    m_recording = true;
    m_error.clear();
    playCue(true);
    showIndicator();
    if (language != "auto")
        beginSession(modelLanguage(language));
    publish();
    return statusJson();
}

QJsonObject Engine::stop() {
    if (!m_recording)
        return QJsonObject{{"ok", true}, {"phase", "idle"}, {"text", m_hasLast ? m_last.text : QString()}};
    m_recording = false;
    endSession();
    if (!m_store->settings().keepMicrophoneReady)
        closeMic();
    playCue(false);
    const QVector<float> captured = m_pcm;
    m_pcm.clear();
    m_committed.clear();
    m_partial.clear();
    hideIndicator();

    const QVector<float> speech = trimSilence(captured);
    if (speech.size() < 16000 / 5) {
        publish();
        return QJsonObject{{"ok", true}, {"phase", "idle"}, {"text", ""}};
    }
    QString language = m_store->settings().language;
    if (language == "auto")
        language = detectLanguage(speech);
    const QString packError = ensureLanguage(language);
    if (!packError.isEmpty()) {
        m_pcm = captured;
        failTake(packError);
        return fail(packError);
    }
    QString error;
    const QString heard = secondPass(captured, language, &error);
    if (!error.isEmpty()) {
        m_pcm = captured;
        failTake(error);
        return fail(error);
    }
    if (heard.trimmed().isEmpty()) {
        m_pcm = captured;
        failTake(m_store->settings().historyEnabled
                     ? "Speech detected but no words were recognized. Check History to retry."
                     : "Speech detected but no words were recognized.");
        say(m_error);
        return fail(m_error);
    }
    const QString text = Store::apply(heard, m_store->settings().replacements, nullptr);
    if (!deliver(text, language))
        return fail(m_error);
    QJsonObject result = statusJson();
    result.insert("text", text);
    return result;
}

QJsonObject Engine::cancel() {
    if (!m_recording)
        return statusJson();
    m_recording = false;
    endSession();
    m_pcm.clear();
    m_committed.clear();
    m_partial.clear();
    if (!m_store->settings().keepMicrophoneReady)
        closeMic();
    playCue(false);
    hideIndicator();
    publish();
    return statusJson();
}

bool Engine::deliver(const QString &text, const QString &language) {
    HistoryItem item;
    item.text = text;
    item.language = language;
    item.pack = m_loadedPack;
    item = m_store->addHistory(item, nullptr);
    m_last = item;
    m_hasLast = !item.id.isEmpty();
    if (!text.isEmpty()) {
        QStringList arguments;
        if (m_store->settings().autoPaste)
            arguments << "--universal" << text;
        else
            arguments << "--copy-only" << text;
        QProcess paste;
        paste.start("omarchy-clipboard-paste-text", arguments);
        if (!paste.waitForFinished(5000) || paste.exitStatus() != QProcess::NormalExit || paste.exitCode() != 0) {
            m_error = m_hasLast ? "Clipboard delivery failed. Recover your dictation from History."
                                : "Clipboard delivery failed. History is off.";
            say(m_error);
            publish();
            return false;
        }
    }
    publish();
    return true;
}

void Engine::failTake(const QString &error) {
    HistoryItem item;
    item.failed = true;
    item.error = error;
    item.language = m_store->settings().language;
    item.pack = m_loadedPack;
    m_store->addHistory(item, m_pcm.isEmpty() ? nullptr : &m_pcm);
    m_pcm.clear();
    m_error = error;
    publish();
}

QJsonObject Engine::transcribeFile(const QString &path, const QString &languageOverride) {
    if (!m_ready)
        return fail(m_error.isEmpty() ? QString("Widiwidi is not ready") : m_error);
    if (m_recording)
        return fail("Stop the current dictation before transcribing a file");
    QString error;
    const QVector<float> pcm = readCommandPcm(path, &error);
    if (!error.isEmpty())
        return fail(error);
    const QVector<float> speech = trimSilence(pcm);
    if (speech.size() < 16000 / 5)
        return QJsonObject{{"ok", true}, {"text", ""}, {"language", m_store->settings().language}};
    QString language = languageOverride.isEmpty() ? m_store->settings().language : languageOverride;
    if (language == "auto")
        language = detectLanguage(speech);
    const QString packError = ensureLanguage(language);
    if (!packError.isEmpty())
        return fail(packError);
    const QString heard = secondPass(pcm, language, &error);
    if (!error.isEmpty())
        return fail(error);
    if (heard.isEmpty())
        return fail("Speech detected but no words were recognized");
    const QString text = Store::apply(heard, m_store->settings().replacements, nullptr);
    return QJsonObject{{"ok", true}, {"text", text}, {"language", m_activeLanguage}, {"pack", m_loadedPack}};
}

void Engine::refreshHistory() {
    rememberLast();
    publish();
}

void Engine::rememberLast() {
    m_last = {};
    m_hasLast = false;
    if (!m_store->settings().historyEnabled)
        return;
    for (int offset = 0; offset < m_store->historyCount(); offset += 50) {
        for (const HistoryItem &item : m_store->history(50, offset)) {
            if (!item.failed && !item.text.isEmpty()) {
                m_last = item;
                m_hasLast = true;
                return;
            }
        }
    }
}

QJsonObject Engine::lastJson() const {
    if (!m_hasLast)
        return QJsonObject{};
    return QJsonObject{
        {"id", m_last.id},
        {"text", m_last.text},
        {"language", m_last.language},
        {"pack", m_last.pack},
        {"createdAt", double(m_last.createdAtMs)},
        {"failed", m_last.failed},
        {"error", m_last.error},
    };
}

QJsonObject Engine::statusJson() const {
    const Settings settings = m_store->settings();
    return QJsonObject{
        {"ok", true},
        {"ready", m_ready},
        {"settingsRevision", m_settingsRevision},
        {"phase", m_recording ? "recording" : "idle"},
        {"loadedPack", m_loadedPack},
        {"language", settings.language},
        {"activeLanguage", m_activeLanguage},
        {"microphone", settings.microphone.isEmpty() ? QString("default") : settings.microphone},
        {"partial", m_recording && settings.historyEnabled ? indicatorText() : QString()},
        {"download", m_download},
        {"error", m_error},
        {"booting", m_booting},
        {"last", lastJson()},
    };
}

QJsonObject Engine::fail(const QString &error) const {
    QJsonObject result = statusJson();
    result.insert("ok", false);
    result.insert("error", error);
    return result;
}

// Announce changes without writing vocabulary or preferences into status.json.
// A new service instance also gets a distinct revision.
void Engine::settingsChanged() {
    m_settingsRevision = QUuid::createUuid().toString();
    publish();
}

void Engine::publish() {
    QDir().mkpath(paths::runtimeDir());
    QSaveFile file(paths::statusPath());
    file.setDirectWriteFallback(false);
    if (file.open(QIODevice::WriteOnly)) {
        file.write(QJsonDocument(statusJson()).toJson(QJsonDocument::Indented));
        file.commit();
    }
    emit changed();
}

QJsonArray Engine::microphones() const {
    QProcess pactl;
    pactl.start("pactl", {"-f", "json", "list", "sources"});
    if (!pactl.waitForFinished(4000))
        return {};
    QJsonArray listed;
    const QString fallback = defaultMicrophone();
    for (const QJsonValue &value : QJsonDocument::fromJson(pactl.readAllStandardOutput()).array()) {
        const QJsonObject source = value.toObject();
        const QString name = source.value("name").toString();
        if (name.isEmpty())
            continue;
        listed.append(QJsonObject{
            {"name", name},
            {"description", source.value("description").toString()},
            {"monitor", name.endsWith(".monitor")},
            {"default", name == fallback},
        });
    }
    return listed;
}

QString Engine::defaultMicrophone() const {
    QProcess pactl;
    pactl.start("pactl", {"get-default-source"});
    if (!pactl.waitForFinished(2000))
        return {};
    return QString::fromUtf8(pactl.readAllStandardOutput()).trimmed();
}
