// Port of QuickRoute.UI.Forms.SelectUICultureForm ("Select language").
//
// Cultures are identified by name. FastRoute ships English plus the 8 original translations
// (resources/translations/<name>.json), so the available names are: en, cs, de, fi, fr, it, lt, no, ru, sv.
#pragma once

#include <QDialog>
#include <QString>
#include <QStringList>

class QComboBox;

namespace fr::ui {

class SelectUICultureForm : public QDialog {
    Q_OBJECT
public:
    explicit SelectUICultureForm(QWidget* parent = nullptr);

    static QStringList availableCultures();
    // Native display name (e.g. "Deutsch", "Svenska").
    static QString nativeName(const QString& cultureName);
    // Maps any culture name (e.g. "sv-SE", "nb-NO", "en-GB") to one of availableCultures(); empty if none matches.
    static QString matchAvailableCulture(const QString& cultureName);

    // Selected culture name (one of availableCultures()).
    QString uiCulture() const;
    // Selects the matching culture; falls back to the first (English) like the original.
    void setUiCulture(const QString& value);

private:
    QComboBox* uiCultureDropdown_ = nullptr;
};

}  // namespace fr::ui
