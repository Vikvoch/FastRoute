// Port of QuickRoute.UI.Classes.LapGridViewPrinter: prints / previews the lap (split times) grid.
//
// FastRoute: when Qt PrintSupport is linked (QT_PRINTSUPPORT_LIB), QPrintDialog / QPrintPreviewDialog are used
// like the original. Without it, print() writes a PDF file chosen by the user and preview() opens a temporary
// PDF with the default viewer.
#pragma once

#include <QPointer>
#include <QString>

class QPagedPaintDevice;
class QTableView;
class QWidget;

namespace fr::ui {

class LapGridViewPrinter {
public:
    explicit LapGridViewPrinter(QTableView* dataGridView);

    void print(const QString& title);
    void preview(const QString& title);

    // Renders all pages of the grid onto the device (used by print/preview; also handy for PDF export and tests).
    static void printAllPages(QTableView* dataGridView, QPagedPaintDevice* device, const QString& title);

private:
    QPointer<QTableView> dataGridView_;
};

}  // namespace fr::ui
