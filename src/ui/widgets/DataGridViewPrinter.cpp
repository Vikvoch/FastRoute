#include "ui/widgets/DataGridViewPrinter.h"

#include <QAbstractItemModel>
#include <QApplication>
#include <QFontMetricsF>
#include <QHeaderView>
#include <QMessageBox>
#include <QPagedPaintDevice>
#include <QPainter>
#include <QStyle>
#include <QStyleOptionViewItem>
#include <QTableView>

#include <algorithm>
#include <exception>

namespace fr::ui {

namespace {

// Graphics.MeasureString approximation: GDI+ adds 1/6 em of padding on each side of the text.
QSizeF measureString(QPainter& g, const QString& text, const QFont& font) {
    const QFontMetricsF fm(font, g.device());
    const QStringList lines = text.split(QLatin1Char('\n'));
    double width = 0.0;
    for (const QString& line : lines) width = std::max(width, fm.horizontalAdvance(line));
    return QSizeF(width + fm.height() / 3.0, fm.lineSpacing() * std::max<qsizetype>(1, lines.size()));
}

void drawString(QPainter& g, const QString& text, const QFont& font, const QColor& color, const QRectF& rect, int alignment) {
    g.save();
    g.setFont(font);
    g.setPen(color);
    g.drawText(rect, alignment | Qt::TextSingleLine, text);
    g.restore();
}

}  // namespace

DataGridViewPrinter::DataGridViewPrinter(QTableView* aDataGridView, QPagedPaintDevice* aPrintDocument, bool centerOnPage, bool withTitle,
                                         const QString& titleText, const QFont& titleFont, const QColor& aTitleColor, bool withPaging)
    : dataGridView_(aDataGridView),
      model_(aDataGridView ? aDataGridView->model() : nullptr),
      isCenterOnPage_(centerOnPage),
      isWithPaging_(withPaging),
      isWithTitle_(withTitle),
      titleColor_(aTitleColor),
      titleFont_(titleFont),
      titleText_(titleText) {
    init(aPrintDocument);
}

DataGridViewPrinter::DataGridViewPrinter(QAbstractItemModel* model, QPagedPaintDevice* aPrintDocument, bool centerOnPage, bool withTitle,
                                         const QString& titleText, const QFont& titleFont, const QColor& aTitleColor, bool withPaging)
    : model_(model),
      isCenterOnPage_(centerOnPage),
      isWithPaging_(withPaging),
      isWithTitle_(withTitle),
      titleColor_(aTitleColor),
      titleFont_(titleFont),
      titleText_(titleText) {
    init(aPrintDocument);
}

void DataGridViewPrinter::init(QPagedPaintDevice* aPrintDocument) {
    printDocument_ = aPrintDocument;
    pageNumber_ = 0;
    const QPageLayout layout = printDocument_->pageLayout();
    const int resolution = printDocument_->logicalDpiX();
    // QPageLayout already accounts for the orientation (C# swapped width/height for landscape).
    const QRect fullRect = layout.fullRectPixels(resolution);
    pageWidth_ = fullRect.width();
    pageHeight_ = fullRect.height();
    const QMargins margins = layout.marginsPixels(resolution);
    leftMargin_ = margins.left();
    topMargin_ = margins.top();
    rightMargin_ = margins.right();
    bottomMargin_ = margins.bottom();
    currentRow_ = 0;
}

int DataGridViewPrinter::columnCount() const { return model_ ? model_->columnCount() : 0; }
int DataGridViewPrinter::rowCount() const { return model_ ? model_->rowCount() : 0; }
bool DataGridViewPrinter::isColumnVisible(int column) const { return !dataGridView_ || !dataGridView_->isColumnHidden(column); }
bool DataGridViewPrinter::isRowVisible(int row) const { return !dataGridView_ || !dataGridView_->isRowHidden(row); }

QString DataGridViewPrinter::headerText(int column) const {
    return model_->headerData(column, Qt::Horizontal, Qt::DisplayRole).toString();
}

QString DataGridViewPrinter::cellText(int row, int column) const {
    return model_->data(model_->index(row, column), Qt::DisplayRole).toString();
}

QFont DataGridViewPrinter::headerFont() const {
    if (dataGridView_ && dataGridView_->horizontalHeader()) return dataGridView_->horizontalHeader()->font();
    return cellFont();
}

QFont DataGridViewPrinter::cellFont() const { return dataGridView_ ? dataGridView_->font() : QApplication::font(); }

QColor DataGridViewPrinter::gridColor() const {
    if (dataGridView_) {
        QStyleOptionViewItem opt;
        opt.initFrom(dataGridView_);
        const int c = dataGridView_->style()->styleHint(QStyle::SH_Table_GridLineColor, &opt, dataGridView_);
        return QColor::fromRgba(static_cast<QRgb>(c));
    }
    return QColor(160, 160, 160);
}

bool DataGridViewPrinter::drawCellBorders() const { return !dataGridView_ || dataGridView_->showGrid(); }

void DataGridViewPrinter::calculate(QPainter& g) {
    // FastRoute: the original recalculated (and appended to the column lists) on every page when paging was
    // off, which made multi-page printouts repeat forever; calculate once instead.
    if (pageNumber_ != 0 || !columnPoints_.empty()) return;
    dataGridViewWidth_ = 0.0;
    for (int i = 0; i < columnCount(); i++) {
        QSizeF sizeF = measureString(g, headerText(i), headerFont());
        double num = sizeF.height();
        rowHeaderHeight_ = std::max(sizeF.width(), rowHeaderHeight_);
        for (int j = 0; j < rowCount(); j++) {
            const QFont font = cellFont();
            sizeF = measureString(g, QStringLiteral("Anything"), font);
            rowsHeight_.push_back(sizeF.height());
            sizeF = measureString(g, cellText(j, i), font);
            if (sizeF.width() > num) num = sizeF.width();
        }
        if (isColumnVisible(i)) dataGridViewWidth_ += num;
        columnsWidth_.push_back(num);
    }
    int num2 = 0;
    for (int k = 0; k < columnCount(); k++) {
        if (isColumnVisible(k)) {
            num2 = k;
            break;
        }
    }
    int num3 = columnCount();
    for (int k = columnCount() - 1; k >= 0; k--) {
        if (isColumnVisible(k)) {
            num3 = k + 1;
            break;
        }
    }
    double num4 = dataGridViewWidth_;
    const double num5 = static_cast<double>(pageWidth_) - leftMargin_ - rightMargin_;
    if (dataGridViewWidth_ > num5) {
        num4 = 0.0;
        for (int k = 0; k < columnCount(); k++) {
            if (isColumnVisible(k)) {
                num4 += columnsWidth_[k];
                if (num4 > num5) {
                    num4 -= columnsWidth_[k];
                    columnPoints_.push_back({num2, num3});
                    columnPointsWidth_.push_back(num4);
                    num2 = k;
                    num4 = columnsWidth_[k];
                }
            }
            num3 = k + 1;
        }
    }
    columnPoints_.push_back({num2, num3});
    columnPointsWidth_.push_back(num4);
    columnPoint_ = 0;
}

void DataGridViewPrinter::drawHeader(QPainter& g) {
    currentY_ = topMargin_;
    if (isWithPaging_) {
        pageNumber_++;
        const QString text = QStringLiteral("Page ") + QString::number(pageNumber_);
        QFont font(QStringLiteral("Calibri"));
        font.setPointSizeF(8.0);
        const double h = measureString(g, text, font).height();
        const QRectF layoutRectangle(leftMargin_, currentY_, static_cast<double>(pageWidth_) - rightMargin_ - leftMargin_, h);
        drawString(g, text, font, Qt::black, layoutRectangle, Qt::AlignRight | Qt::AlignTop);
        currentY_ += h;
    }
    if (isWithTitle_) {
        const double h = measureString(g, titleText_, titleFont_).height();
        const QRectF layoutRectangle2(leftMargin_, currentY_, static_cast<double>(pageWidth_) - rightMargin_ - leftMargin_, h);
        drawString(g, titleText_, titleFont_, titleColor_, layoutRectangle2, (isCenterOnPage_ ? Qt::AlignHCenter : Qt::AlignLeft) | Qt::AlignTop);
        currentY_ += h;
    }
    double num = leftMargin_;
    if (isCenterOnPage_) num += (static_cast<double>(pageWidth_) - rightMargin_ - leftMargin_ - columnPointsWidth_[columnPoint_]) / 2.0;

    const QPalette palette = dataGridView_ ? dataGridView_->palette() : QApplication::palette();
    const QColor foreColor = palette.color(QPalette::ButtonText);
    const QColor backColor = palette.color(QPalette::Button);
    const QPen pen(gridColor(), 1.0);
    const QFont font2 = headerFont();
    g.fillRect(QRectF(num, currentY_, columnPointsWidth_[columnPoint_], rowHeaderHeight_), backColor);

    // ColumnHeadersDefaultCellStyle.Alignment: "Right" -> far, "Center" -> center, anything else -> far (sic).
    const Qt::Alignment headerAlignment = dataGridView_ && dataGridView_->horizontalHeader()
                                              ? dataGridView_->horizontalHeader()->defaultAlignment()
                                              : Qt::Alignment(Qt::AlignLeft);
    const int alongText = (headerAlignment & Qt::AlignHCenter) ? Qt::AlignHCenter : Qt::AlignRight;

    for (int i = columnPoints_[columnPoint_][0]; i < columnPoints_[columnPoint_][1]; i++) {
        if (!isColumnVisible(i)) continue;
        const double num2 = columnsWidth_[i];
        // StringFormatFlags.DirectionVertical: text runs top to bottom (rotated 90 degrees clockwise).
        g.save();
        g.translate(num + num2, currentY_);
        g.rotate(90.0);
        drawString(g, headerText(i), font2, foreColor, QRectF(0.0, 0.0, rowHeaderHeight_, num2), alongText | Qt::AlignVCenter);
        g.restore();
        g.save();
        g.setPen(pen);
        g.setBrush(Qt::NoBrush);
        g.drawRect(QRectF(num, currentY_, num2, rowHeaderHeight_));
        g.restore();
        num += num2;
    }
    currentY_ += rowHeaderHeight_;
}

bool DataGridViewPrinter::drawRows(QPainter& g) {
    const QPen pen(gridColor(), 1.0);
    const QPalette palette = dataGridView_ ? dataGridView_->palette() : QApplication::palette();
    const bool alternating = dataGridView_ && dataGridView_->alternatingRowColors();
    while (currentRow_ < rowCount()) {
        if (isRowVisible(currentRow_)) {
            const QFont font = cellFont();
            const QColor foreColor = palette.color(QPalette::Text);
            const QColor brush2 = palette.color(QPalette::Base);
            const QColor brush3 = alternating ? palette.color(QPalette::AlternateBase) : brush2;
            double num = leftMargin_;
            if (isCenterOnPage_) num += (static_cast<double>(pageWidth_) - rightMargin_ - leftMargin_ - columnPointsWidth_[columnPoint_]) / 2.0;
            const double rowHeight = currentRow_ < static_cast<int>(rowsHeight_.size())
                                         ? rowsHeight_[currentRow_]
                                         : measureString(g, QStringLiteral("Anything"), font).height();
            const QRectF rect(num, currentY_, columnPointsWidth_[columnPoint_], rowHeight);
            g.fillRect(rect, currentRow_ % 2 == 0 ? brush2 : brush3);
            for (int i = columnPoints_[columnPoint_][0]; i < columnPoints_[columnPoint_][1]; i++) {
                if (!isColumnVisible(i)) continue;
                // Column DefaultCellStyle.Alignment: "Left" -> near, "Center" -> center, anything else (incl. NotSet) -> far.
                const QVariant alignmentData = model_->data(model_->index(currentRow_, i), Qt::TextAlignmentRole);
                int alignment = Qt::AlignRight;
                if (alignmentData.isValid()) {
                    const int a = alignmentData.toInt();
                    if (a & Qt::AlignLeft) alignment = Qt::AlignLeft;
                    else if (a & Qt::AlignHCenter) alignment = Qt::AlignHCenter;
                }
                const double num2 = columnsWidth_[i];
                drawString(g, cellText(currentRow_, i), font, foreColor, QRectF(num, currentY_, num2, rowHeight), alignment | Qt::AlignVCenter);
                if (drawCellBorders()) {
                    g.save();
                    g.setPen(pen);
                    g.setBrush(Qt::NoBrush);
                    g.drawRect(QRectF(num, currentY_, num2, rowHeight));
                    g.restore();
                }
                num += num2;
            }
            currentY_ += rowHeight;
            if (static_cast<int>(currentY_) > pageHeight_ - topMargin_ - bottomMargin_) {
                currentRow_++;
                return true;
            }
        }
        currentRow_++;
    }
    currentRow_ = 0;
    columnPoint_++;
    if (columnPoint_ == static_cast<int>(columnPoints_.size())) {
        columnPoint_ = 0;
        return false;
    }
    return true;
}

bool DataGridViewPrinter::drawDataGridView(QPainter& g) {
    if (!model_) return false;
    try {
        g.save();
        // Page coordinates (origin at the paper corner) like the GDI print graphics.
        const QRect paintRect = printDocument_->pageLayout().paintRectPixels(printDocument_->logicalDpiX());
        g.translate(-paintRect.topLeft());
        calculate(g);
        drawHeader(g);
        const bool more = drawRows(g);
        g.restore();
        return more;
    } catch (const std::exception& ex) {
        g.restore();
        QMessageBox::critical(nullptr, QCoreApplication::applicationName() + QStringLiteral(" - Error"),
                              QStringLiteral("Operation failed: ") + QString::fromStdString(ex.what()));
        return false;
    }
}

}  // namespace fr::ui
