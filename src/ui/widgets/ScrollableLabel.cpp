#include "ui/widgets/ScrollableLabel.h"

#include <QFontMetricsF>
#include <QPainter>
#include <QScrollBar>

#include <algorithm>
#include <cmath>

namespace fr::ui {

ScrollableLabel::ScrollableLabel(QWidget* parent) : QWidget(parent) {
    scrollbar_ = new QScrollBar(Qt::Vertical, this);
    scrollbar_->setFixedWidth(19);
    scrollbar_->setVisible(false);
    connect(scrollbar_, &QScrollBar::valueChanged, this, [this] { update(); });
    resize(609, 59);
}

void ScrollableLabel::setText(const QString& value) {
    text_ = value;
    measureText();
    update();
}

QSizeF ScrollableLabel::measure(int width) const {
    const QFontMetricsF fm(font());
    const QRectF r = fm.boundingRect(QRectF(0, 0, std::max(1, width), 100000), Qt::TextWordWrap, text_);
    return QSizeF(width, r.height());
}

void ScrollableLabel::measureText() {
    const QMargins padding = contentsMargins();
    const int availableWidth = width() - padding.left() - padding.right();
    const QSizeF lineSize = QFontMetricsF(font()).size(0, QStringLiteral("A"));
    const QSizeF fullSize = measure(availableWidth);
    const QSizeF withScrollbarSize = measure(availableWidth - scrollbar_->width());
    scrollbarVisible_ = static_cast<int>(fullSize.height()) > maxHeight_;
    textSize_ = scrollbarVisible_ ? withScrollbarSize : fullSize;
    int height = padding.top() + padding.bottom() + static_cast<int>(std::ceil(textSize_.height()));
    height = std::min(std::max(height, minHeight_), maxHeight_);
    resizingNow_ = true;
    setFixedHeight(height);  // C# base.Height = ...
    resizingNow_ = false;
    if (scrollbarVisible_) {
        // WinForms: Maximum = text height, LargeChange = maxHeight -> max reachable value = Maximum - LargeChange + 1.
        scrollbar_->setRange(0, std::max(0, static_cast<int>(withScrollbarSize.height()) - maxHeight_ + 1));
        scrollbar_->setPageStep(maxHeight_);
        scrollbar_->setSingleStep(static_cast<int>(lineSize.height()));
    }
    scrollbar_->setVisible(scrollbarVisible_);
    scrollbar_->setGeometry(width() - scrollbar_->width(), 0, scrollbar_->width(), height);
}

void ScrollableLabel::paintEvent(QPaintEvent*) {
    QPainter g(this);
    g.setRenderHint(QPainter::TextAntialiasing);
    const QMargins padding = contentsMargins();
    const QRectF layoutRectangle(padding.left(), padding.top() - (scrollbarVisible_ ? scrollbar_->value() : 0), textSize_.width(),
                                 textSize_.height());
    g.setPen(palette().color(QPalette::WindowText));
    g.drawText(layoutRectangle, Qt::TextWordWrap | Qt::AlignLeft | Qt::AlignTop, text_);
}

void ScrollableLabel::resizeEvent(QResizeEvent* e) {
    QWidget::resizeEvent(e);
    if (!resizingNow_) measureText();
}

}  // namespace fr::ui
