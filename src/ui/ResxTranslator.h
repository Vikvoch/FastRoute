// FastRoute: QTranslator that translates by English source text only (the context is ignored), using the
// JSON tables generated from the original QuickRoute .resx translations (resources/translations/<lang>.json,
// available as ":/translations/<lang>.json").
#pragma once

#include <QHash>
#include <QString>
#include <QStringList>
#include <QTranslator>

namespace fr::ui {

class ResxTranslator : public QTranslator {
    Q_OBJECT
public:
    explicit ResxTranslator(QObject* parent = nullptr);

    // Loads ":/translations/<language>.json" (language: two-letter code, or a culture name like "sv-SE"),
    // plus ":/translations/fastroute_<language>.json" with the strings FastRoute added.
    // Returns false (and stays empty) for English or unknown languages.
    bool loadLanguage(const QString& language);
    // Loads a JSON object file mapping English source text -> translation.
    bool loadFile(const QString& fileName);

    QString translate(const char* context, const char* sourceText, const char* disambiguation = nullptr, int n = -1) const override;
    bool isEmpty() const override { return table_.isEmpty(); }
    const QString& language() const { return language_; }

    // The original translations (de, fi, fr, it, lt, no, ru, sv) and Czech.
    static QStringList availableLanguages();
    // Two-letter language of a culture name ("sv-SE" -> "sv", "nb" -> "no"); empty if not available (English).
    static QString languageForCulture(const QString& cultureName);
    // Default UI culture: the system language if a translation exists, otherwise "en".
    static QString defaultUiCulture();

private:
    QHash<QString, QString> table_;
    QString language_;
};

}  // namespace fr::ui
