#pragma once

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <QVector>

struct Replacement {
    QString from;
    QString to;
};

struct HistoryItem {
    QString id;
    QString text;
    QString language;
    QString pack;
    QString error;
    bool failed = false;
    qint64 createdAtMs = 0;
    bool hasAudio = false;
};

struct Settings {
    QString language = "auto";
    QString microphone;
    bool keepMicrophoneReady = false;
    bool autoPaste = true;
    bool soundEffects = true;
    double soundVolume = 0.7;
    bool showIndicator = true;
    bool historyEnabled = true;
    qint64 retentionSeconds = 48 * 60 * 60;
    QVector<Replacement> replacements;
};

struct PreviewResult {
    QString output;
    QJsonArray changes;
};

// Settings, replacement rules, and dictation history. The service is the only
// writer. Vocabulary is text replacement after recognition: TinyASR is not
// asked to bias the audio toward these words.
class Store {
public:
    Store(QString configDir, QString dataDir);

    Settings settings() const { return m_settings; }
    QString configDir() const { return m_configDir; }
    QString dataDir() const { return m_dataDir; }
    QString modelsDir() const { return m_dataDir + "/models"; }

    QString setLanguage(const QString &id);
    QString setMicrophone(const QString &id);
    QString setBool(const QString &key, bool value);
    QString setVolume(double value);
    // Refuses, without deleting, when a shorter period would drop entries and
    // confirm is false. wouldDelete is set either way.
    QString setRetention(qint64 seconds, bool confirm, int *wouldDelete);

    QString replace(const QString &from, const QString &to);
    QString removeReplacement(const QString &from);
    PreviewResult preview(const QString &text) const;
    static QString apply(const QString &text, const QVector<Replacement> &rules, QJsonArray *changes);

    QVector<HistoryItem> history(int limit, int offset) const;
    int historyCount() const { return m_history.size(); }
    int expiredCount(qint64 retentionSeconds) const;
    // Refuses unless confirm is true. Never deletes on the refusal path.
    QString deleteHistory(const QString &id, bool confirm);
    QString clearHistory(bool confirm, int *wouldDelete);
    HistoryItem addHistory(HistoryItem item, const QVector<float> *pcm);
    HistoryItem historyItem(const QString &id) const;
    QString updateHistoryText(const QString &id, const QString &text, const QString &language, const QString &pack);
    QVector<float> loadAudio(const QString &id) const;
    void prune();

    QJsonObject settingsJson() const;
    QJsonObject historyJson(int limit, int offset) const;

private:
    void load();
    bool saveSettings() const;
    QString commitSettings(const Settings &previous);
    bool saveHistory() const;
    bool writeAtomic(const QString &path, const QJsonDocument &document) const;
    QString audioPath(const QString &id) const;

    QString m_configDir;
    QString m_dataDir;
    Settings m_settings;
    QVector<HistoryItem> m_history;
};
