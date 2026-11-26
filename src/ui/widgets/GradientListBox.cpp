#include "ui/widgets/GradientListBox.h"

#include "core/Gradient.h"

#include <QApplication>
#include <QPainter>
#include <QStyledItemDelegate>

namespace fr::ui {

class GradientListBoxDelegate : public QStyledItemDelegate {
public:
    explicit GradientListBoxDelegate(GradientListBox* owner) : QStyledItemDelegate(owner), owner_(owner) {}

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override {
        return QSize(QStyledItemDelegate::sizeHint(option, index).width(), 20);  // ItemHeight = 20
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override {
        const GradientPtr gradient = owner_->gradientAt(index.row());
        if (!gradient) return;
        const QRect bounds = option.rect;
        const bool selected = option.state & QStyle::State_Selected;
        painter->save();
        painter->fillRect(bounds, selected ? option.palette.highlight() : option.palette.base());
        painter->translate(bounds.topLeft());
        const int w = bounds.width(), h = bounds.height();
        const QRect rect(4, 4, w - owner_->nameWidth_ - 4, h - 8);
        Gradient::fillCheckerboardRectangle(*painter, rect, 3);
        gradient->draw(*painter, rect, 0.0, 1.0, Gradient::Direction::Horizontal);
        painter->setPen(Qt::black);
        painter->setBrush(Qt::NoBrush);
        painter->drawRect(QRect(3, 3, w - owner_->nameWidth_ - 3, h - 7));
        painter->setPen(selected ? option.palette.highlightedText().color() : option.palette.text().color());
        painter->setFont(option.font);
        const QRect textRect(w - owner_->nameWidth_ + owner_->namePadding_, 0, owner_->nameWidth_ - owner_->namePadding_, h);
        painter->drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, gradient->name());
        painter->restore();
        if (option.state & QStyle::State_HasFocus) {
            QStyleOptionFocusRect focus;
            focus.rect = bounds;
            focus.state = option.state;
            focus.palette = option.palette;
            QApplication::style()->drawPrimitive(QStyle::PE_FrameFocusRect, &focus, painter);
        }
    }

private:
    GradientListBox* owner_;
};

GradientListBox::GradientListBox(QWidget* parent) : QListWidget(parent) {
    setItemDelegate(new GradientListBoxDelegate(this));
    setSelectionMode(QAbstractItemView::SingleSelection);
    setUniformItemSizes(true);
}

void GradientListBox::setGradients(const std::vector<GradientPtr>& gradients) {
    const QSignalBlocker blocker(this);
    clear();
    gradients_ = gradients;
    for (size_t i = 0; i < gradients_.size(); i++) addItem(QString());
    blocker.unblock();
    if (gradients_.empty()) emit currentRowChanged(-1);
    else setCurrentRow(0);
}

GradientPtr GradientListBox::gradientAt(int index) const {
    return index >= 0 && index < static_cast<int>(gradients_.size()) ? gradients_[index] : nullptr;
}

GradientPtr GradientListBox::selectedGradient() const { return gradientAt(currentRow()); }

}  // namespace fr::ui
