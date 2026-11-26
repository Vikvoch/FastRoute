#include "ui/widgets/LapGridViewPrinter.h"

#include "core/Strings.h"
#include "ui/widgets/DataGridViewPrinter.h"

#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QPageLayout>
#include <QPagedPaintDevice>
#include <QPainter>
#include <QPdfWriter>
#include <QTableView>
#include <QUrl>

#ifdef QT_PRINTSUPPORT_LIB
#include <QPrintDialog>
#include <QPrintPreviewDialog>
#include <QPrinter>
#endif

namespace fr::ui {

namespace {

QFont titleFont() {
    QFont f(QStringLiteral("Calibri"));
    f.setPointSizeF(10.0);
    f.setBold(true);
    return f;
}

QString documentName(const QString& title) { return QStringLiteral("%1 - %2").arg(QStringLiteral("FastRoute"), title); }

// Margins(40, 40, 40, 40) in 1/100 inch.
void setupLayout(QPagedPaintDevice* device) {
    device->setPageMargins(QMarginsF(0.4, 0.4, 0.4, 0.4), QPageLayout::Inch);
}

}  // namespace

LapGridViewPrinter::LapGridViewPrinter(QTableView* dataGridView) : dataGridView_(dataGridView) {}

void LapGridViewPrinter::printAllPages(QTableView* dataGridView, QPagedPaintDevice* device, const QString& title) {
    DataGridViewPrinter printer(dataGridView, device, false, true, title, titleFont(), Qt::black, false);
    QPainter painter(device);
    if (!painter.isActive()) return;
    int guard = 0;
    while (printer.drawDataGridView(painter) && ++guard < 10000) device->newPage();
}

#ifdef QT_PRINTSUPPORT_LIB

void LapGridViewPrinter::print(const QString& title) {
    QPrinter printer(QPrinter::HighResolution);
    QPrintDialog dialog(&printer, dataGridView_ ? dataGridView_->window() : nullptr);
    dialog.setOption(QAbstractPrintDialog::PrintToFile, false);
    dialog.setOption(QAbstractPrintDialog::PrintSelection, false);
    dialog.setOption(QAbstractPrintDialog::PrintPageRange, false);
    dialog.setOption(QAbstractPrintDialog::PrintCurrentPage, false);
    if (dialog.exec() != QDialog::Accepted) return;
    printer.setDocName(documentName(title));
    setupLayout(&printer);
    printer.setFullPage(true);
    printAllPages(dataGridView_, &printer, title);
}

void LapGridViewPrinter::preview(const QString& title) {
    QPrinter printer(QPrinter::HighResolution);
    QPrintDialog dialog(&printer, dataGridView_ ? dataGridView_->window() : nullptr);
    dialog.setOption(QAbstractPrintDialog::PrintToFile, false);
    dialog.setOption(QAbstractPrintDialog::PrintSelection, false);
    dialog.setOption(QAbstractPrintDialog::PrintPageRange, false);
    dialog.setOption(QAbstractPrintDialog::PrintCurrentPage, false);
    if (dialog.exec() != QDialog::Accepted) return;
    printer.setDocName(documentName(title));
    setupLayout(&printer);
    printer.setFullPage(true);
    QPrintPreviewDialog previewDialog(&printer, dataGridView_ ? dataGridView_->window() : nullptr);
    QObject::connect(&previewDialog, &QPrintPreviewDialog::paintRequested, [this, title](QPrinter* p) {
        printAllPages(dataGridView_, p, title);
    });
    previewDialog.exec();
}

#else

void LapGridViewPrinter::print(const QString& title) {
    const QString fileName = QFileDialog::getSaveFileName(dataGridView_ ? dataGridView_->window() : nullptr, Strings::Print(),
                                                          QDir::home().filePath(title + QStringLiteral(".pdf")),
                                                          QStringLiteral("PDF (*.pdf)"));
    if (fileName.isEmpty()) return;
    QPdfWriter writer(fileName);
    writer.setTitle(documentName(title));
    writer.setResolution(300);
    setupLayout(&writer);
    printAllPages(dataGridView_, &writer, title);
}

void LapGridViewPrinter::preview(const QString& title) {
    const QString fileName = QDir::temp().filePath(QStringLiteral("FastRoute-print-preview.pdf"));
    {
        QPdfWriter writer(fileName);
        writer.setTitle(documentName(title));
        writer.setResolution(300);
        setupLayout(&writer);
        printAllPages(dataGridView_, &writer, title);
    }
    QDesktopServices::openUrl(QUrl::fromLocalFile(fileName));
}

#endif

}  // namespace fr::ui
