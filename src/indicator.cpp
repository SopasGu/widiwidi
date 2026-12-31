#include "indicator.h"

#include <QJsonDocument>
#include <QJsonObject>

void IndicatorState::applyLine(const QByteArray &json) {
    const QJsonObject object = QJsonDocument::fromJson(json).object();
    if (object.isEmpty())
        return;
    m_phase = object.value("phase").toString(m_phase);
    m_line = object.value("text").toString();
    emit changed();
}
