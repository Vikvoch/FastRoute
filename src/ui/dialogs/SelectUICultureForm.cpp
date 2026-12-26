#include "ui/dialogs/SelectUICultureForm.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QLocale>
#include <QPushButton>

namespace fr::ui {

QStringList SelectUICultureForm::availableCultures() {
    // FastRoute: the original read the list from app.config ("cultures").
    return {QStringLiteral("en"), QStringLiteral("cs"), QStringLiteral("de"), QStringLiteral("fi"), QStringLiteral("fr"), QStringLiteral("it"),
            QStringLiteral("lt"), QStringLiteral("no"), QStringLiteral("ru"), QStringLiteral("sv")};
}

QString SelectUICultureForm::nativeName(const QString& cultureName) {
    QLocale locale = cultureName == QLatin1String("no") ? QLocale(QLocale::NorwegianBokmal, QLocale::Norway)
                     : cultureName == QLatin1String("en") ? QLocale(QLocale::English, QLocale::UnitedKingdom)
                                                          : QLocale(cultureName);
    QString name = locale.nativeLanguageName();
    if (name.isEmpty()) return cultureName;
    name[0] = name[0].toUpper();
    return name;
}

QString SelectUICultureForm::matchAvailableCulture(const QString& cultureName) {
    if (cultureName.isEmpty()) return {};
    QString language = cultureName.section(QLatin1Char('-'), 0, 0).section(QLatin1Char('_'), 0, 0).toLower();
    if (language == QLatin1String("nb") || language == QLatin1String("nn")) language = QStringLiteral("no");
    return availableCultures().contains(language) ? language : QString();
}

SelectUICultureForm::SelectUICultureForm(QWidget* parent) : QDialog(parent) {
    setWindowTitle(tr("Select language"));
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);

    uiCultureDropdown_ = new QComboBox(this);  // DropDownList
    for (const QString& name : availableCultures()) uiCultureDropdown_->addItem(nativeName(name), name);
    uiCultureDropdown_->setMinimumWidth(179);
    auto* ok = new QPushButton(tr("OK"), this);
    ok->setDefault(true);
    connect(ok, &QPushButton::clicked, this, &QDialog::accept);

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->addWidget(uiCultureDropdown_, 1);
    layout->addWidget(ok);
    resize(287, sizeHint().height());
    setMinimumWidth(200);
    setMaximumSize(1000, sizeHint().height());
}

QString SelectUICultureForm::uiCulture() const { return uiCultureDropdown_->currentData().toString(); }

void SelectUICultureForm::setUiCulture(const QString& value) {
    const int index = uiCultureDropdown_->findData(matchAvailableCulture(value));
    uiCultureDropdown_->setCurrentIndex(index >= 0 ? index : 0);
}

}  // namespace fr::ui
