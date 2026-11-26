// Port of QuickRoute.Controls.GradientListBox: owner-drawn list of gradients (preview + name).
#pragma once

#include "core/Fwd.h"

#include <QListWidget>

#include <vector>

namespace fr::ui {

class GradientListBox : public QListWidget {
    Q_OBJECT
public:
    explicit GradientListBox(QWidget* parent = nullptr);

    int nameWidth() const { return nameWidth_; }
    void setNameWidth(int v) { nameWidth_ = v; viewport()->update(); }
    int namePadding() const { return namePadding_; }
    void setNamePadding(int v) { namePadding_ = v; viewport()->update(); }

    // C# DataSource = list: replaces the items (selects the first item like a data-bound ListBox).
    void setGradients(const std::vector<GradientPtr>& gradients);
    const std::vector<GradientPtr>& gradients() const { return gradients_; }

    GradientPtr gradientAt(int index) const;
    // C# SelectedItem (nullptr if none).
    GradientPtr selectedGradient() const;
    int selectedIndex() const { return currentRow(); }
    void setSelectedIndex(int index) { setCurrentRow(index); }

private:
    friend class GradientListBoxDelegate;
    int nameWidth_ = 100;
    int namePadding_ = 8;
    std::vector<GradientPtr> gradients_;
};

}  // namespace fr::ui
