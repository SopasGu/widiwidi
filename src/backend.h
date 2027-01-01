#pragma once

#include <QJsonObject>
#include <QLocalSocket>
#include <QObject>
#include <QVariantList>
#include <QVector>

// Settings window state. It talks to the dictation service over a socket and
// never loads a speech model. Requests are asynchronous, so the window can
// appear before the service has answered.
class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool ready READ ready NOTIFY statusChanged)
    Q_PROPERTY(bool connected READ connected NOTIFY statusChanged)
    Q_PROPERTY(bool booting READ booting NOTIFY statusChanged)
    Q_PROPERTY(QString phase READ phase NOTIFY statusChanged)
    Q_PROPERTY(QString language READ language NOTIFY settingsChanged)
    Q_PROPERTY(QString activeLanguage READ activeLanguage NOTIFY statusChanged)
    Q_PROPERTY(QString loadedPack READ loadedPack NOTIFY statusChanged)
    Q_PROPERTY(QString microphone READ microphone NOTIFY settingsChanged)
    Q_PROPERTY(QString defaultMicrophone READ defaultMicrophone NOTIFY audioChanged)
    Q_PROPERTY(QString partial READ partial NOTIFY statusChanged)
    Q_PROPERTY(QString lastText READ lastText NOTIFY statusChanged)
    Q_PROPERTY(QString notice READ notice NOTIFY noticeChanged)
    Q_PROPERTY(bool needsConfirm READ needsConfirm NOTIFY noticeChanged)
    Q_PROPERTY(int wouldDelete READ wouldDelete NOTIFY noticeChanged)
    Q_PROPERTY(bool battery READ battery NOTIFY statusChanged)
    Q_PROPERTY(bool historyEnabled READ historyEnabled NOTIFY settingsChanged)
    Q_PROPERTY(bool autoPaste READ autoPaste NOTIFY settingsChanged)
    Q_PROPERTY(bool soundEffects READ soundEffects NOTIFY settingsChanged)
    Q_PROPERTY(double soundVolume READ soundVolume NOTIFY settingsChanged)
    Q_PROPERTY(bool showIndicator READ showIndicator NOTIFY settingsChanged)
    Q_PROPERTY(bool keepMicrophoneReady READ keepMicrophoneReady NOTIFY settingsChanged)
    Q_PROPERTY(bool launchAtLogin READ launchAtLogin NOTIFY settingsChanged)
    Q_PROPERTY(double retentionSeconds READ retentionSeconds NOTIFY settingsChanged)
    Q_PROPERTY(QString previewOutput READ previewOutput NOTIFY previewChanged)
    Q_PROPERTY(QVariantList languages READ languages NOTIFY settingsChanged)
    Q_PROPERTY(QVariantList devices READ devices NOTIFY audioChanged)
    Q_PROPERTY(QVariantList replacements READ replacements NOTIFY settingsChanged)
    Q_PROPERTY(QVariantList history READ history NOTIFY historyChanged)

public:
    explicit Backend(QObject *parent = nullptr);

    bool ready() const { return m_ready; }
    bool connected() const { return m_connected; }
    bool booting() const { return m_booting; }
    QString phase() const { return m_phase; }
    QString language() const { return m_language; }
    QString activeLanguage() const { return m_activeLanguage; }
    QString loadedPack() const { return m_loadedPack; }
    QString microphone() const { return m_microphone; }
    QString defaultMicrophone() const { return m_defaultMicrophone; }
    QString partial() const { return m_partial; }
    QString lastText() const { return m_lastText; }
    QString notice() const { return m_notice; }
    bool needsConfirm() const { return m_needsConfirm; }
    int wouldDelete() const { return m_wouldDelete; }
    bool battery() const { return m_battery; }
    bool historyEnabled() const { return m_historyEnabled; }
    bool autoPaste() const { return m_autoPaste; }
    bool soundEffects() const { return m_soundEffects; }
    double soundVolume() const { return m_soundVolume; }
    bool showIndicator() const { return m_showIndicator; }
    bool keepMicrophoneReady() const { return m_keepMicrophoneReady; }
    bool launchAtLogin() const { return m_launchAtLogin; }
    double retentionSeconds() const { return m_retentionSeconds; }
    QString previewOutput() const { return m_previewOutput; }
    QVariantList languages() const { return m_languages; }
    QVariantList devices() const { return m_devices; }
    QVariantList replacements() const { return m_replacements; }
    QVariantList history() const { return m_history; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void setLanguage(const QString &id);
    Q_INVOKABLE void selectMicrophone(const QString &name);
    Q_INVOKABLE void setFlag(const QString &key, bool value);
    Q_INVOKABLE void setVolume(double value);
    Q_INVOKABLE void setRetention(double seconds, bool confirm);
    Q_INVOKABLE void setLaunch(bool enabled);
    Q_INVOKABLE void replace(const QString &from, const QString &to);
    Q_INVOKABLE void removeReplacement(const QString &from);
    Q_INVOKABLE void preview(const QString &text);
    Q_INVOKABLE void deleteHistory(const QString &id, bool confirm);
    Q_INVOKABLE void clearHistory(bool confirm);
    Q_INVOKABLE void retryHistory(const QString &id);

signals:
    void statusChanged();
    void settingsChanged();
    void audioChanged();
    void historyChanged();
    void noticeChanged();
    void previewChanged();

private:
    void enqueue(const QJsonObject &request);
    void pump();
    void finishRequest();
    void apply(const QJsonObject &request, const QJsonObject &response);
    void failConnection(const QString &message);
    static QString microphoneOrDefault(const QString &value);

    bool m_ready = false;
    bool m_connected = false;
    bool m_booting = false;
    bool m_battery = false;
    bool m_historyEnabled = true;
    bool m_autoPaste = true;
    bool m_soundEffects = true;
    bool m_showIndicator = true;
    bool m_keepMicrophoneReady = false;
    bool m_launchAtLogin = false;
    bool m_needsConfirm = false;
    int m_wouldDelete = 0;
    double m_soundVolume = 0.7;
    double m_retentionSeconds = 48 * 60 * 60;
    QString m_settingsRevision;
    QString m_phase = "idle";
    QString m_language = "auto";
    QString m_activeLanguage;
    QString m_loadedPack;
    QString m_microphone = "default";
    QString m_defaultMicrophone;
    QString m_partial;
    QString m_lastText;
    QString m_notice;
    QString m_previewOutput;
    QVariantList m_languages;
    QVariantList m_devices;
    QVariantList m_replacements;
    QVariantList m_history;
    QVector<QJsonObject> m_queue;
    QJsonObject m_inflight;
    QLocalSocket *m_socket = nullptr;
    QByteArray m_buffer;
    bool m_startedService = false;
};
