#include "ui/dialogs/AboutBox.h"

#include "core/Foundation.h"
#include "core/UpdateInfo.h"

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
    logo->setAlignment(Qt::AlignHCenter | Qt::AlignTop);
    logo->setMinimumWidth(150);

    auto* quickRouteLabel = new QLabel(QStringLiteral("FastRoute"), this);
    QFont titleFont = quickRouteLabel->font();
    titleFont.setPointSizeF(15.75);
    titleFont.setBold(true);
    quickRouteLabel->setFont(titleFont);

    auto* versionLabel = new QLabel(fr::format(tr("Version {0}"), formattedVersion()), this);
    const auto text = [this](const QString& s) {
        auto* label = new QLabel(s, this);
        label->setWordWrap(true);
        label->setFixedWidth(400);
        return label;
    };
    const auto link = [](const QString& url, const QString& caption) { return QStringLiteral("<a href=\"%1\">%2</a>").arg(url, caption.toHtmlEscaped()); };
    auto* description = text(tr("Route analysis for orienteering. FastRoute puts your GPS track on the map and shows where you lost time."));
    QString items;
    for (const QString& s : {tr("Adjusts the route to a scanned, photographed or exported map"),
                             tr("Shows pace, speed, heart rate, altitude and map reading along the route"),
                             tr("Split times, graphs and the distribution of your pace"),
                             tr("Keeps your races with their details and results from ORIS, also with a map exchange"),
                             tr("Uploads events to your own website; exports images, GPX and Google Earth files"),
                             tr("Opens and saves QuickRoute files")})
        items += QStringLiteral("<li>") + s.toHtmlEscaped() + QStringLiteral("</li>");
    auto* features = text(QStringLiteral("<ul style=\"margin: 0 0 0 -24px\">") + items + QStringLiteral("</ul>"));
    const QString repository = QString::fromLatin1(update::kRepositoryUrl);
    auto* author = text(tr("Author: %1").arg(link(QStringLiteral("https://github.com/Vikvoch"), QStringLiteral("Vikvoch"))));
    author->setObjectName("author");
    author->setOpenExternalLinks(true);
    auto* source = text(tr("Source code: %1").arg(link(repository, repository.section(QStringLiteral("//"), 1))));
    source->setObjectName("repository");
    source->setOpenExternalLinks(true);
    auto* original = text(tr("Based on %1 by Mats Troeng").arg(link(QStringLiteral("https://github.com/matstroeng/quickroute"), QStringLiteral("QuickRoute"))));
    original->setOpenExternalLinks(true);
    auto* closeButton = new QPushButton(tr("Close"), this);
    closeButton->setDefault(true);
    connect(closeButton, &QPushButton::clicked, this, &QDialog::reject);

    auto* texts = new QVBoxLayout();
    texts->setSpacing(8);
    texts->addSpacing(14);
    texts->addWidget(quickRouteLabel);
    texts->addWidget(versionLabel);
    texts->addWidget(description);
    texts->addWidget(features);
    texts->addSpacing(4);
    auto* credits = new QVBoxLayout();
    credits->setSpacing(3);
    for (QLabel* l : {author, source, original}) credits->addWidget(l);
    texts->addLayout(credits);
    texts->addSpacing(6);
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
