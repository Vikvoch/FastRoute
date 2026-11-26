// Port of QuickRoute.Controls.GradientComboBox and GradientListItem: combo box showing gradient previews.
#pragma once

#include "core/Fwd.h"

#include <QComboBox>
#include <QString>

#include <memory>
#include <vector>

namespace fr::ui {

class GradientListItem {
public:
    GradientListItem(const GradientPtr& gradient, const QString& fileName) : gradient_(gradient), fileName_(fileName) {}
    const GradientPtr& gradient() const { return gradient_; }
    void setGradient(const GradientPtr& v) { gradient_ = v; }
    const QString& fileName() const { return fileName_; }
    void setFileName(const QString& v) { fileName_ = v; }

private:
    GradientPtr gradient_;
    QString fileName_;
};
using GradientListItemPtr = std::shared_ptr<GradientListItem>;

class GradientComboBox : public QComboBox {
    Q_OBJECT
public:
    explicit GradientComboBox(QWidget* parent = nullptr);

    void addGradientItem(const GradientListItemPtr& item);
    void clearGradientItems();
    GradientListItemPtr gradientItemAt(int index) const;
    GradientListItemPtr selectedGradientItem() const { return gradientItemAt(currentIndex()); }
    const std::vector<GradientListItemPtr>& gradientItems() const { return items_; }

protected:
    void paintEvent(QPaintEvent* e) override;

private:
    std::vector<GradientListItemPtr> items_;
};

}  // namespace fr::ui
