#include "ui/dialogs/UrlDialog.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace fr::ui {

UrlDialog::UrlDialog(QWidget* parent) : QDialog(parent) {
    setWindowTitle(tr("Add urls"));
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);
    resize(633, 189);
    setMinimumSize(482, 167);

    auto* uiInformation = new QLabel(tr("Type the web addresses of the files you would like to add, one per line."), this);
    uiInformation->setWordWrap(true);
    uiInformation->setContentsMargins(4, 4, 4, 4);
    urls_ = new QPlainTextEdit(this);
    urls_->setLineWrapMode(QPlainTextEdit::NoWrap);
    urls_->setTabChangesFocus(true);

    auto* ok = new QPushButton(tr("OK"), this);
    auto* cancel = new QPushButton(tr("Cancel"), this);
    connect(ok, &QPushButton::clicked, this, &QDialog::accept);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);

    auto* buttons = new QHBoxLayout();
    buttons->addStretch();
    buttons->addWidget(ok);
    buttons->addWidget(cancel);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 9, 12, 12);
    layout->addWidget(uiInformation);
    layout->addWidget(urls_, 1);
    layout->addLayout(buttons);
}

std::vector<QString> UrlDialog::urls() const {
    std::vector<QString> list;
    const QStringList lines = urls_->toPlainText().split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (QString line : lines) {
        if (line.endsWith(QLatin1Char('\r'))) line.chop(1);
        if (line.isEmpty()) continue;
        if (!line.startsWith(QLatin1String("http")) && !line.startsWith(QLatin1String("ftp"))) line = QStringLiteral("http://") + line;
        list.push_back(line);
    }
    return list;
}

void UrlDialog::setUrls(const std::vector<QString>& value) {
    QStringList lines(value.begin(), value.end());
    QString text = lines.join(QLatin1Char('\n'));
    while (text.startsWith(QLatin1Char('\n')) || text.startsWith(QLatin1Char('\r'))) text.remove(0, 1);
    while (text.endsWith(QLatin1Char('\n')) || text.endsWith(QLatin1Char('\r'))) text.chop(1);
    urls_->setPlainText(text);
}

void UrlDialog::showEvent(QShowEvent* e) {
    QDialog::showEvent(e);
    urls_->setFocus();
    urls_->selectAll();  // urls_Enter
}

}  // namespace fr::ui
