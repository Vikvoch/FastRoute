// Port of QuickRoute.UI.Classes.DataGridViewPrinter: prints the contents of a grid (QTableView /
// QAbstractItemModel) page by page, splitting columns over several pages when they don't fit.
//
// FastRoute: the "print document" is any QPagedPaintDevice (QPrinter, QPdfWriter); its page layout gives the
// paper size and margins. All measurements are in device pixels instead of GDI's 1/100 inch.
#pragma once

#include <QColor>
#include <QFont>
#include <QPointer>
#include <QString>

#include <array>
#include <vector>

class QAbstractItemModel;
class QPagedPaintDevice;
class QPainter;
class QTableView;

namespace fr::ui {

class DataGridViewPrinter {
public:
    // Hidden rows/columns, fonts, colors and grid settings are taken from the view.
    DataGridViewPrinter(QTableView* aDataGridView, QPagedPaintDevice* aPrintDocument, bool centerOnPage, bool withTitle,
                        const QString& titleText, const QFont& titleFont, const QColor& aTitleColor, bool withPaging);
    // FastRoute: model-only variant (all rows/columns visible, application font and palette).
    DataGridViewPrinter(QAbstractItemModel* model, QPagedPaintDevice* aPrintDocument, bool centerOnPage, bool withTitle,
                        const QString& titleText, const QFont& titleFont, const QColor& aTitleColor, bool withPaging);

    // Draws the next page; returns true if there are more pages (call printDocument->newPage() and draw again).
    bool drawDataGridView(QPainter& g);

private:
    void init(QPagedPaintDevice* aPrintDocument);
    void calculate(QPainter& g);
    void drawHeader(QPainter& g);
    bool drawRows(QPainter& g);

    int columnCount() const;
    int rowCount() const;
    bool isColumnVisible(int column) const;
    bool isRowVisible(int row) const;
    QString headerText(int column) const;
    QString cellText(int row, int column) const;
    QFont headerFont() const;
    QFont cellFont() const;
    QColor gridColor() const;
    bool drawCellBorders() const;

    int currentRow_ = 0;
    int pageNumber_ = 0;
    int bottomMargin_ = 0;
    int columnPoint_ = 0;
    std::vector<std::array<int, 2>> columnPoints_;
    std::vector<double> columnPointsWidth_;
    std::vector<double> columnsWidth_;
    double currentY_ = 0.0;
    QPointer<QTableView> dataGridView_;
    QPointer<QAbstractItemModel> model_;
    double dataGridViewWidth_ = 0.0;
    bool isCenterOnPage_ = false;
    bool isWithPaging_ = false;
    bool isWithTitle_ = false;
    int leftMargin_ = 0;
    int pageHeight_ = 0;
    int pageWidth_ = 0;
    QPagedPaintDevice* printDocument_ = nullptr;
    int rightMargin_ = 0;
    double rowHeaderHeight_ = 0.0;
    std::vector<double> rowsHeight_;
    QColor titleColor_;
    QFont titleFont_;
    QString titleText_;
    int topMargin_ = 0;
};

}  // namespace fr::ui
