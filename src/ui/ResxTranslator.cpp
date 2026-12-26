#include "ui/ResxTranslator.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QRegularExpression>

namespace fr::ui {

ResxTranslator::ResxTranslator(QObject* parent) : QTranslator(parent) {}

QStringList ResxTranslator::availableLanguages() { return {"cs", "de", "fi", "fr", "it", "lt", "no", "ru", "sv"}; }

QString ResxTranslator::languageForCulture(const QString& cultureName) {
    QString lang = cultureName.section(QRegularExpression("[-_]"), 0, 0).toLower();
    if (lang == "nb" || lang == "nn") lang = "no";
    return availableLanguages().contains(lang) ? lang : QString();
}

QString ResxTranslator::defaultUiCulture() {
    const QString lang = languageForCulture(QLocale::system().name());
    return lang.isEmpty() ? QStringLiteral("en") : lang;
}

bool ResxTranslator::loadLanguage(const QString& language) {
    table_.clear();
    language_.clear();
    const QString lang = languageForCulture(language);
    if (lang.isEmpty()) return false;
    if (!loadFile(":/translations/" + lang + ".json")) return false;
    // FastRoute's own strings (not in QuickRoute): kept apart, gen_translations.py rewrites <lang>.json.
    loadFile(":/translations/fastroute_" + lang + ".json");
    language_ = lang;
    return true;
}

bool ResxTranslator::loadFile(const QString& fileName) {
    QFile f(fileName);
    if (!f.open(QIODevice::ReadOnly)) return false;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) return false;
    const QJsonObject o = doc.object();
    for (auto it = o.begin(); it != o.end(); ++it)
        if (it.value().isString() && !it.value().toString().isEmpty()) table_.insert(it.key(), it.value().toString());
    return !table_.isEmpty();
}

QString ResxTranslator::translate(const char* /*context*/, const char* sourceText, const char* disambiguation, int /*n*/) const {
    if (!sourceText || table_.isEmpty()) return QString();
    // FastRoute: "text|disambiguation" for a word that needs another translation in one place.
    if (disambiguation) {
        const auto special = table_.constFind(QString::fromUtf8(sourceText) + QLatin1Char('|') + QString::fromUtf8(disambiguation));
        if (special != table_.constEnd()) return special.value();
    }
    const auto it = table_.constFind(QString::fromUtf8(sourceText));
    return it == table_.constEnd() ? QString() : it.value();
}

}  // namespace fr::ui
