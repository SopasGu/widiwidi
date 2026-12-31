#pragma once

#include <QObject>
#include <QString>

// The recording pill. The service feeds it JSON lines on stdin. It does not
// load a speech model.
class IndicatorState : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString phase READ phase NOTIFY changed)
    Q_PROPERTY(QString line READ line NOTIFY changed)

public:
    QString phase() const { return m_phase; }
    QString line() const { return m_line; }
    void applyLine(const QByteArray &json);

signals:
    void changed();

private:
    QString m_phase = "recording";
    QString m_line;
};
