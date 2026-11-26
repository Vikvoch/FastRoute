#include "ui/widgets/GradientComboBox.h"

#include "core/Gradient.h"

#include <QPainter>
#include <QStyledItemDelegate>
#include <QStylePainter>

namespace fr::ui {

namespace {
class GradientComboBoxDelegate : public QStyledItemDelegate {
public:
    explicit GradientComboBoxDelegate(GradientComboBox* owner) : QStyledItemDelegate(owner), owner_(owner) {}

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override {
        const GradientListItemPtr item = owner_->gradientItemAt(index.row());
        if (!item || !item->gradient()) return;
        painter->save();
        painter->fillRect(option.rect, option.palette.base());
        item->gradient()->draw(*painter, option.rect, 0.0, 1.0, Gradient::Direction::Horizontal);
        painter->restore();
        if (option.state & QStyle::State_Selected) {
            painter->setPen(QPen(option.palette.highlight().color(), 1, Qt::DotLine));
            painter->drawRect(option.rect.adjusted(0, 0, -1, -1));
        }
    }

private:
    GradientComboBox* owner_;
};
}  // namespace

GradientComboBox::GradientComboBox(QWidget* parent) : QComboBox(parent) {
    setItemDelegate(new GradientComboBoxDelegate(this));  // DrawMode.OwnerDrawFixed
}

void GradientComboBox::addGradientItem(const GradientListItemPtr& item) {
    items_.push_back(item);
    addItem(item && item->gradient() ? item->gradient()->name() : QString());
}

void GradientComboBox::clearGradientItems() {
    items_.clear();
    clear();
}

GradientListItemPtr GradientComboBox::gradientItemAt(int index) const {
    return index >= 0 && index < static_cast<int>(items_.size()) ? items_[index] : nullptr;
}

void GradientComboBox::paintEvent(QPaintEvent*) {
    QStylePainter painter(this);
    QStyleOptionComboBox opt;
    initStyleOption(&opt);
    opt.currentText.clear();
    painter.drawComplexControl(QStyle::CC_ComboBox, opt);
    const GradientListItemPtr item = selectedGradientItem();
    if (item && item->gradient()) {
        const QRect r = style()->subControlRect(QStyle::CC_ComboBox, &opt, QStyle::SC_ComboBoxEditField, this).adjusted(1, 1, -1, -1);
        item->gradient()->draw(painter, r, 0.0, 1.0, Gradient::Direction::Horizontal);
    }
}

}  // namespace fr::ui
