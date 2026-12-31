#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

// One INT4 TinyASR file and the language ids that select it. English is only
// the en-ru-uk pack. A language that also appears inside another pack (fa,
// bn) uses the pack named for that language.
struct Pack {
    QString id;
    QStringList languages;
};

const QVector<Pack> &packs();

// The pack a language id downloads, or empty when this build has none.
// "en" is always en-ru-uk. "auto" has no pack of its own.
QString packForLanguage(const QString &language);

bool knownLanguage(const QString &language);

// Codes handed to tinylid, base codes first so a script variant returns the
// spelling listed first.
QString tinylidCandidates();

QString languageLabel(const QString &language);
