#include "ui/dialogs/GradientEditor.h"

#include "core/Gradient.h"
#include "core/GradientColorEntry.h"
#include "core/Strings.h"
#include "ui/dialogs/ColorChooser.h"
#include "ui/widgets/GradientListBox.h"

#include <QEvent>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPainter>
#include <QPolygon>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace fr::ui {

GradientEditor::GradientEditor(QWidget* parent) : QDialog(parent) {
    setWindowTitle(tr("Gradient editor"));
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);
    resize(533, 333);
    setMinimumSize(541 - 8, 277 - 34);  // MinimumSize includes the window frame in WinForms

    // Available gradients
    auto* availableGradients = new QGroupBox(tr("Available gradients"), this);
    gradientList_ = new GradientListBox(availableGradients);
    gradientList_->setNameWidth(100);
    gradientList_->setNamePadding(8);
    addGradient_ = new QPushButton(tr("&Add gradient"), availableGradients);
    deleteGradient_ = new QPushButton(tr("&Delete gradient"), availableGradients);
    auto* availableLayout = new QVBoxLayout(availableGradients);
    availableLayout->setContentsMargins(6, 6, 6, 3);
    availableLayout->addWidget(gradientList_, 1);
    availableLayout->addWidget(addGradient_);
    availableLayout->addWidget(deleteGradient_);
    availableGradients->setFixedWidth(194);

    // Gradient properties
    auto* gradientProperties = new QGroupBox(tr("Gradient properties"), this);
    auto* gradientNameLabel = new QLabel(tr("&Name:"), gradientProperties);
    gradientNameTextbox_ = new QLineEdit(gradientProperties);
    gradientNameLabel->setBuddy(gradientNameTextbox_);
    gradientPanel_ = new QWidget(gradientProperties);
    gradientPanel_->setFixedHeight(68);
    gradientPanel_->setMouseTracking(true);
    gradientPanel_->setAttribute(Qt::WA_OpaquePaintEvent);
    gradientPanel_->installEventFilter(this);
    auto* uiInformation = new QLabel(
        tr("Click anywhere in the gradient area to add a color marker. Drag a color marker to move its position. Double "
           "click a color marker to change its color. Right-click a marker to delete it."),
        gradientProperties);
    uiInformation->setWordWrap(true);
    uiInformation->setFrameShape(QFrame::Box);
    uiInformation->setContentsMargins(4, 4, 4, 4);
    uiInformation->setAutoFillBackground(true);
    QPalette infoPalette = uiInformation->palette();
    infoPalette.setColor(QPalette::Window, infoPalette.color(QPalette::ToolTipBase));  // SystemColors.Info
    infoPalette.setColor(QPalette::WindowText, infoPalette.color(QPalette::ToolTipText));
    uiInformation->setPalette(infoPalette);
    uiInformation->setMinimumHeight(63);
    auto* propertiesLayout = new QVBoxLayout(gradientProperties);
    propertiesLayout->setContentsMargins(6, 6, 6, 6);
    propertiesLayout->setSpacing(3);
    propertiesLayout->addWidget(gradientNameLabel);
    propertiesLayout->addWidget(gradientNameTextbox_);
    propertiesLayout->addSpacing(20);
    propertiesLayout->addWidget(gradientPanel_);
    propertiesLayout->addStretch(1);
    propertiesLayout->addWidget(uiInformation);

    auto* ok = new QPushButton(tr("OK"), this);
    auto* cancel = new QPushButton(tr("Cancel"), this);
    connect(ok, &QPushButton::clicked, this, &QDialog::accept);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);

    auto* groups = new QHBoxLayout();
    groups->addWidget(availableGradients);
    groups->addWidget(gradientProperties, 1);
    auto* buttons = new QHBoxLayout();
    buttons->addStretch();
    buttons->addWidget(ok);
    buttons->addWidget(cancel);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 12, 18, 12);
    layout->addLayout(groups, 1);
    layout->addLayout(buttons);

    setTabOrder(gradientList_, addGradient_);
    setTabOrder(addGradient_, deleteGradient_);
    setTabOrder(deleteGradient_, gradientNameTextbox_);
    setTabOrder(gradientNameTextbox_, ok);
    setTabOrder(ok, cancel);

    connect(gradientList_, &QListWidget::currentRowChanged, this, [this] { gradientListSelectedIndexChanged(); });
    connect(gradientNameTextbox_, &QLineEdit::textChanged, this, [this] { gradientNameTextboxTextChanged(); });
    connect(addGradient_, &QPushButton::clicked, this, [this] { addGradientClicked(); });
    connect(deleteGradient_, &QPushButton::clicked, this, [this] { deleteGradientClicked(); });
    gradientNameTextbox_->installEventFilter(this);

    gradientList_->setGradients(gradients_);
    createGradientRectangle();
}

GradientPtr GradientEditor::currentGradient() const { return gradientList_->selectedGradient(); }

void GradientEditor::setCurrentGradient(const GradientPtr& value) {
    if (value) {
        for (size_t i = 0; i < gradients_.size(); i++) {
            if (gradients_[i] && gradients_[i]->equals(*value)) {
                gradientList_->setSelectedIndex(static_cast<int>(i));
                return;
            }
        }
    }
    gradientList_->setSelectedIndex(-1);
}

void GradientEditor::setGradients(const std::vector<GradientPtr>& value) {
    gradients_ = value;
    gradientList_->setGradients(gradients_);
}

void GradientEditor::createGradientRectangle() {
    gradientRectangle_ = QRect(PaddingLeft, PaddingTop, gradientPanel_->width() - (PaddingLeft + PaddingRight),
                               gradientPanel_->height() - (PaddingTop + PaddingBottom));
}

void GradientEditor::paintGradientPanel() {
    // FastRoute: the original drew into a back buffer and blitted it; Qt widgets are double-buffered already.
    QPainter g(gradientPanel_);
    g.fillRect(gradientPanel_->rect(), gradientPanel_->palette().color(QPalette::Window));
    const GradientPtr gradient = currentGradient();
    if (!gradient) return;
    Gradient::fillCheckerboardRectangle(g, gradientRectangle_, 8);
    gradient->draw(g, gradientRectangle_, 0.0, 1.0, Gradient::Direction::Horizontal);
    g.setPen(Qt::black);
    g.setBrush(Qt::NoBrush);
    g.drawRect(QRect(gradientRectangle_.left() - 1, gradientRectangle_.top() - 1, gradientRectangle_.width() + 2,
                     gradientRectangle_.height() + 1));
    drawColorEntryMarkers(g);
}

void GradientEditor::drawColorEntryMarkers(QPainter& g) {
    const int bottom = gradientRectangle_.y() + gradientRectangle_.height();  // .NET Bottom
    g.fillRect(QRect(0, bottom + 1, gradientPanel_->width(), gradientPanel_->height() - bottom),
               gradientPanel_->palette().color(QPalette::Window));
    const GradientPtr gradient = currentGradient();
    for (const GradientColorEntryPtr& colorEntry : gradient->colorEntries()) {
        if (colorEntry != activeGradientColorEntry_) {
            const int x = gradientRectangle_.left() + static_cast<int>(colorEntry->location() * gradientRectangle_.width());
            drawColorEntryMarker(g, QPoint(x, bottom + 1), colorEntryMarkerSize_, colorEntry->color(), Qt::black);
        }
    }
    if (activeGradientColorEntry_) {
        const int x = gradientRectangle_.left() + static_cast<int>(activeGradientColorEntry_->location() * gradientRectangle_.width());
        drawColorEntryMarker(g, QPoint(x, bottom + 1), colorEntryMarkerSize_, activeGradientColorEntry_->color(), Qt::blue);
    }
}

void GradientEditor::drawColorEntryMarker(QPainter& g, const QPoint& point, const QSize& size, const QColor& color,
                                          const QColor& borderColor) {
    const int halfWidth = size.width() / 2;
    const QPolygon points({QPoint(point.x(), point.y()), QPoint(point.x() + halfWidth, point.y() + halfWidth),
                           QPoint(point.x() + halfWidth, point.y() + size.height() - 1),
                           QPoint(point.x() - halfWidth, point.y() + size.height() - 1),
                           QPoint(point.x() - halfWidth, point.y() + halfWidth)});
    g.setPen(borderColor);
    g.setBrush(borderColor);
    g.drawPolygon(points);
    const QRect rect(point.x() - halfWidth + 1, point.y() + halfWidth + 1, size.width() - 2, size.height() - halfWidth - 2);
    Gradient::fillCheckerboardRectangle(g, rect, rect.width() / 3);
    g.fillRect(rect, color);
}

void GradientEditor::refreshGradientList() { gradientList_->viewport()->update(); }

GradientColorEntryPtr GradientEditor::getGradientColorEntryFromLocation(int x) const {
    for (const GradientColorEntryPtr& colorEntry : currentGradient()->colorEntries()) {
        const int entryX = gradientRectangle_.left() + static_cast<int>(colorEntry->location() * gradientRectangle_.width());
        if (std::abs(x - entryX) <= colorEntryMarkerSize_.width() / 2) return colorEntry;
    }
    return nullptr;
}

double GradientEditor::getColorEntryLocationFromX(int x) const {
    return std::min(1.0, std::max(0.0, static_cast<double>(x - gradientRectangle_.left()) / gradientRectangle_.width()));
}

QString GradientEditor::createUniqueGradientName(const QString& name) const {
    int number = 1;
    QString text = name;
    while (true) {
        bool unique = true;
        for (const GradientPtr& gradient : gradients_) {
            if (gradient && text == gradient->name()) {
                unique = false;
                break;
            }
        }
        if (unique) break;
        number++;
        text = name + QStringLiteral(" (") + QString::number(number) + QLatin1Char(')');
    }
    return text;
}

bool GradientEditor::eventFilter(QObject* watched, QEvent* event) {
    if (watched == gradientPanel_) {
        switch (event->type()) {
        case QEvent::Paint: paintGradientPanel(); return true;
        case QEvent::Resize: createGradientRectangle(); gradientPanel_->update(); break;
        case QEvent::MouseMove: gradientPanelMouseMove(static_cast<QMouseEvent*>(event)->position().toPoint().x()); break;
        case QEvent::MouseButtonPress: {
            auto* me = static_cast<QMouseEvent*>(event);
            gradientPanelMouseDown(me->position().toPoint().x(), me->button());
            break;
        }
        case QEvent::MouseButtonRelease: gradientPanelMouseUp(); break;
        case QEvent::MouseButtonDblClick: {
            // WinForms raises MouseDown for the second click too, then MouseDoubleClick.
            auto* me = static_cast<QMouseEvent*>(event);
            gradientPanelMouseDown(me->position().toPoint().x(), me->button());
            if (me->button() == Qt::LeftButton) gradientPanelMouseDoubleClick(me->position().toPoint().x());
            break;
        }
        case QEvent::Leave: gradientPanelMouseLeave(); break;
        default: break;
        }
    } else if (watched == gradientNameTextbox_ && event->type() == QEvent::FocusIn) {
        QTimer::singleShot(0, gradientNameTextbox_, &QLineEdit::selectAll);
    }
    return QDialog::eventFilter(watched, event);
}

void GradientEditor::showEvent(QShowEvent* e) {
    QDialog::showEvent(e);
    gradientNameTextbox_->setFocus();  // GradientEditor_Activated
}

void GradientEditor::gradientPanelMouseMove(int x) {
    if (!currentGradient()) return;
    if (draggingGradientColorEntryNow_) {
        if (activeGradientColorEntry_) activeGradientColorEntry_->setLocation(getColorEntryLocationFromX(x));
        gradientPanel_->update();
        refreshGradientList();
        return;
    }
    const GradientColorEntryPtr previous = activeGradientColorEntry_;
    activeGradientColorEntry_ = getGradientColorEntryFromLocation(x);
    if (previous != activeGradientColorEntry_) gradientPanel_->update();
}

void GradientEditor::gradientPanelMouseDown(int x, Qt::MouseButton button) {
    const GradientPtr gradient = currentGradient();
    if (!gradient) return;
    activeGradientColorEntry_ = getGradientColorEntryFromLocation(x);
    if (activeGradientColorEntry_) {
        if (button == Qt::LeftButton) {
            draggingGradientColorEntryNow_ = true;
        } else if (button == Qt::RightButton) {
            auto& entries = gradient->colorEntries();
            entries.erase(std::remove(entries.begin(), entries.end(), activeGradientColorEntry_), entries.end());
        }
    } else if (button == Qt::LeftButton) {
        const double location = getColorEntryLocationFromX(x);
        const QColor color = gradient->getColor(location);
        gradient->colorEntries().push_back(std::make_shared<GradientColorEntry>(color, location));
    }
    gradientPanel_->update();
    refreshGradientList();
}

void GradientEditor::gradientPanelMouseUp() {
    if (currentGradient()) {
        draggingGradientColorEntryNow_ = false;
        gradientPanel_->update();
        refreshGradientList();
    }
}

void GradientEditor::gradientPanelMouseLeave() {
    if (currentGradient()) {
        activeGradientColorEntry_ = nullptr;
        gradientPanel_->update();
    }
}

void GradientEditor::gradientPanelMouseDoubleClick(int x) {
    if (!currentGradient()) return;
    activeGradientColorEntry_ = getGradientColorEntryFromLocation(x);
    if (!activeGradientColorEntry_) return;
    const GradientColorEntryPtr colorEntry = activeGradientColorEntry_;
    ColorChooser colorChooser(this);
    colorChooser.setColor(colorEntry->color());
    if (colorChooser.exec() == QDialog::Accepted) {
        colorEntry->setColor(colorChooser.color());
    }
    draggingGradientColorEntryNow_ = false;  // FastRoute: the release event went to the modal dialog
    gradientPanel_->update();
    refreshGradientList();
}

void GradientEditor::gradientListSelectedIndexChanged() {
    activeGradientColorEntry_ = nullptr;
    if (const GradientPtr gradient = currentGradient()) {
        const QSignalBlocker blocker(gradientNameTextbox_);
        gradientNameTextbox_->setText(gradient->name());
    }
    gradientPanel_->update();
}

void GradientEditor::gradientNameTextboxTextChanged() {
    if (const GradientPtr gradient = currentGradient()) gradient->setName(gradientNameTextbox_->text());  // FastRoute: null check
    refreshGradientList();
}

void GradientEditor::addGradientClicked() {
    auto gradient = std::make_shared<Gradient>();
    gradient->setName(createUniqueGradientName(fr::Strings::NewGradient()));
    gradients_.push_back(gradient);
    gradientList_->setGradients(gradients_);
    gradientList_->setSelectedIndex(static_cast<int>(gradients_.size()) - 1);
    deleteGradient_->setEnabled(!gradients_.empty());
    gradientNameTextbox_->setFocus();
}

void GradientEditor::deleteGradientClicked() {
    int index = gradientList_->selectedIndex();
    if (index < 0 || index >= static_cast<int>(gradients_.size())) return;  // FastRoute: guard
    gradients_.erase(gradients_.begin() + index);
    if (index > static_cast<int>(gradients_.size()) - 1) index = static_cast<int>(gradients_.size()) - 1;
    gradientList_->setGradients(gradients_);
    gradientList_->setSelectedIndex(index);
    deleteGradient_->setEnabled(!gradients_.empty());
}

}  // namespace fr::ui
