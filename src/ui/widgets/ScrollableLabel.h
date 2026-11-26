// Port of QuickRoute.Controls.ScrollableLabel: word-wrapped text whose height adapts between minHeight and
// maxHeight, with a vertical scroll bar when the text does not fit (used for the dynamic help text).
#pragma once

#include <QSizeF>
#include <QWidget>

class QScrollBar;

namespace fr::ui {

class ScrollableLabel : public QWidget {
    Q_OBJECT
public:
    explicit ScrollableLabel(QWidget* parent = nullptr);

    QString text() const { return text_; }
    void setText(const QString& value);

    int minHeight() const { return minHeight_; }
    void setMinHeight(int v) { minHeight_ = v; }
    int maxHeight() const { return maxHeight_; }
    void setMaxHeight(int v) { maxHeight_ = v; }

    bool scrollbarVisible() const { return scrollbarVisible_; }

protected:
    void paintEvent(QPaintEvent* e) override;
    void resizeEvent(QResizeEvent* e) override;

private:
    void measureText();
    QSizeF measure(int width) const;

    QScrollBar* scrollbar_;
    QString text_;
    QSizeF textSize_;
    int minHeight_ = 16;
    int maxHeight_ = 32;
    bool scrollbarVisible_ = false;
    bool resizingNow_ = false;
};

}  // namespace fr::ui
