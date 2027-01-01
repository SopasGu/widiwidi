#pragma once

#include "store.h"

#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QProcess>
#include <QSet>

struct tinyasr_models;
struct tinyasr_session;
struct TinylidModel;

// The speech engine. It loads TinyASR through the C API on this thread, never
// from the settings window. Recognition is CPU-only. The text that is pasted
// is the second pass; streaming text only updates the indicator.
class Engine : public QObject {
    Q_OBJECT

public:
    explicit Engine(Store *store, QObject *parent = nullptr);
    ~Engine() override;

    void boot();
    bool downloading() const { return !m_download.isEmpty(); }
    QJsonObject statusJson() const;
    QJsonObject start(const QString &device);
    QJsonObject stop();
    QJsonObject cancel();
    QJsonObject transcribeFile(const QString &path, const QString &languageOverride = {});
    void refreshHistory();
    void settingsChanged();
    QString selectLanguage(const QString &language);
    // Downloads the pack for an explicit language when it is not on disk yet.
    QString ensureLanguage(const QString &language);
    QJsonArray microphones() const;
    QString defaultMicrophone() const;
    void applyCapturePolicy();

    static QJsonObject runtimeLibrary();
    static QJsonObject englishPack(const QString &modelsDir);

signals:
    void changed();

private:
    void publish();
    bool ensureFile(const QString &finalName, const QString &gzName, const QString &announcement, QString *error);
    bool loadPack(const QString &id, QString *error);
    bool loadLid(QString *error);
    void unloadPack();
    void freeLid();
    QString modelLanguage(const QString &requested) const;
    bool openMic(const QString &device);
    void closeMic();
    void recorderFailed();
    void onAudio();
    void beginSession(const QString &language);
    void endSession();
    void pushStream(const float *pcm, int samples);
    void notePartial(const QString &text);
    QString indicatorText() const;
    QVector<float> trimSilence(const QVector<float> &pcm) const;
    QString detectLanguage(const QVector<float> &pcm) const;
    QString secondPass(const QVector<float> &pcm, const QString &language, QString *error);
    void playCue(bool starting);
    void showIndicator();
    void hideIndicator();
    void writeIndicator();
    bool deliver(const QString &text, const QString &language);
    void failTake(const QString &error);
    void rememberLast();
    QJsonObject lastJson() const;
    QJsonObject fail(const QString &error) const;

    Store *m_store = nullptr;
    tinyasr_models *m_models = nullptr;
    tinyasr_session *m_session = nullptr;
    TinylidModel *m_lid = nullptr;
    QString m_settingsRevision;
    QString m_loadedPack;
    QStringList m_loadedLanguages;
    QString m_activeLanguage;
    bool m_detected = false;
    bool m_ready = false;
    bool m_booting = false;
    bool m_recording = false;
    QString m_error;
    QString m_download;
    QSet<QString> m_announced;
    QVector<float> m_pcm;
    QString m_committed;
    QString m_partial;
    QByteArray m_leftover;
    QProcess *m_recorder = nullptr;
    QString m_openDevice;
    QProcess *m_indicator = nullptr;
    HistoryItem m_last;
    bool m_hasLast = false;
    QElapsedTimer m_partialClock;
};
