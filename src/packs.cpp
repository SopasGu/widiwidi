#include "packs.h"

#include <QHash>
#include <QLocale>

namespace {

const QVector<Pack> &table() {
    static const QVector<Pack> packs = {
        {"en-ru-uk", {"en", "ru", "uk"}},
        {"am", {"am"}},
        {"ar", {"ar"}},
        {"be", {"be"}},
        {"bn", {"bn"}},
        {"el", {"el"}},
        {"fa", {"fa"}},
        {"he", {"he"}},
        {"ja", {"ja"}},
        {"ko", {"ko"}},
        {"ku", {"ku", "ku-Kurmanji", "ku-Sorani"}},
        {"mn", {"mn"}},
        {"my", {"my"}},
        {"tg", {"tg"}},
        {"tk", {"tk"}},
        {"uz", {"uz", "uz-Latn", "uz-Cyrl"}},
        {"vi", {"vi"}},
        {"yue", {"yue"}},
        {"zh", {"zh", "zh-Hans", "zh-Hant"}},
        {"en-es-it-pt", {"es", "it", "pt"}},
        {"en-km", {"km"}},
        {"fr-de", {"fr", "de"}},
        {"bg-sr-hr-bs-sl-mk", {"bg", "sr", "hr", "bs", "sl", "mk", "sr-Cyrl", "sr-Latn"}},
        {"gu-bn-pa-si-or-as", {"gu", "pa", "si", "or", "as"}},
        {"hi-mr-ur", {"hi", "mr", "ur"}},
        {"hu-fi-et", {"hu", "fi", "et"}},
        {"id-ms", {"id", "ms"}},
        {"ka-hy", {"ka", "hy"}},
        {"kk-ky", {"kk", "ky"}},
        {"lt-lv", {"lt", "lv"}},
        {"nl-sv-no-da-is-af", {"nl", "sv", "no", "da", "is", "af", "nb", "nn"}},
        {"pl-cs-sk", {"pl", "cs", "sk"}},
        {"ro-sq", {"ro", "sq"}},
        {"ta-te-kn-ml", {"ta", "te", "kn", "ml"}},
        {"th-lo", {"th", "lo"}},
        {"tr-az", {"tr", "az"}},
        {"tt-ba", {"tt", "ba"}},
    };
    return packs;
}

} // namespace

const QVector<Pack> &packs() { return table(); }

QString packForLanguage(const QString &language) {
    const QString key = language.trimmed();
    if (key.isEmpty() || key.compare("auto", Qt::CaseInsensitive) == 0)
        return {};
    if (key.compare("en", Qt::CaseInsensitive) == 0 || key.startsWith("en-", Qt::CaseInsensitive))
        return "en-ru-uk";

    QString exact;
    QString listed;
    for (const Pack &pack : table()) {
        if (pack.id.compare(key, Qt::CaseInsensitive) == 0)
            exact = pack.id;
        for (const QString &code : pack.languages) {
            if (code.compare(key, Qt::CaseInsensitive) == 0 && listed.isEmpty())
                listed = pack.id;
        }
    }
    if (!exact.isEmpty())
        return exact;
    if (!listed.isEmpty())
        return listed;

    const QString base = key.section('-', 0, 0);
    if (base.compare(key, Qt::CaseInsensitive) != 0)
        return packForLanguage(base);
    return {};
}

bool knownLanguage(const QString &language) {
    if (language.compare("auto", Qt::CaseInsensitive) == 0)
        return true;
    return !packForLanguage(language).isEmpty();
}

QString tinylidCandidates() {
    QStringList codes;
    for (const Pack &pack : table()) {
        for (const QString &code : pack.languages) {
            if (!code.contains('-') && !codes.contains(code, Qt::CaseInsensitive))
                codes << code;
        }
    }
    return codes.join(',');
}

QString languageLabel(const QString &language) {
    if (language.compare("auto", Qt::CaseInsensitive) == 0)
        return QString();
    const QLocale locale(language);
    const QString native = locale.nativeLanguageName();
    if (!native.isEmpty())
        return native;
    return language;
}
