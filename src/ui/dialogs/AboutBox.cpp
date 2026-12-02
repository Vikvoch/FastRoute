#include "ui/dialogs/AboutBox.h"

#include "core/Foundation.h"

#include <QCoreApplication>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <QVersionNumber>

namespace fr::ui {

QString AboutBox::formattedVersion() {
    const QVersionNumber version = QVersionNumber::fromString(QCoreApplication::applicationVersion());
    QString s = QString::number(version.majorVersion()) + QLatin1Char('.') + QString::number(version.minorVersion());
    if (version.microVersion() > 0) s += QLatin1Char('.') + QString::number(version.microVersion());
    return s;
}

AboutBox::AboutBox(QWidget* parent) : QDialog(parent) {
    // FastRoute: the original showed "About QuickRoute" on a QuickRoute background bitmap; FastRoute shows its own
    // name and icon and credits the original.
    setWindowTitle(tr("About %1").arg(QStringLiteral("FastRoute")));
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);

    auto* logo = new QLabel(this);
    logo->setPixmap(QIcon(QStringLiteral(":/logo/mark.svg")).pixmap(QSize(112, 112), devicePixelRatioF()));
    logo->setAlignment(Qt::AlignCenter);
    logo->setMinimumWidth(150);

    auto* quickRouteLabel = new QLabel(QStringLiteral("FastRoute"), this);
    QFont titleFont = quickRouteLabel->font();
    titleFont.setPointSizeF(15.75);
    titleFont.setBold(true);
    quickRouteLabel->setFont(titleFont);

    auto* versionLabel = new QLabel(fr::format(tr("Version {0}"), formattedVersion()), this);
    auto* developerLabel = new QLabel(tr("Based on QuickRoute by Mats Troeng"), this);
    auto* closeButton = new QPushButton(tr("Close"), this);
    closeButton->setDefault(true);
    connect(closeButton, &QPushButton::clicked, this, &QDialog::reject);

    auto* texts = new QVBoxLayout();
    texts->setSpacing(8);
    texts->addSpacing(14);
    texts->addWidget(quickRouteLabel);
    texts->addWidget(versionLabel);
    texts->addWidget(developerLabel);
    texts->addStretch();
    auto* buttons = new QHBoxLayout();
    buttons->addStretch();
    buttons->addWidget(closeButton);
    texts->addLayout(buttons);

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(12, 12, 12, 8);
    layout->addWidget(logo);
    layout->addLayout(texts, 1);
    setMinimumSize(484, 183);
    layout->setSizeConstraint(QLayout::SetFixedSize);  // FormBorderStyle.FixedDialog
}

}  // namespace fr::ui
