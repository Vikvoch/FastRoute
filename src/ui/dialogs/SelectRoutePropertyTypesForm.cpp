#include "ui/dialogs/SelectRoutePropertyTypesForm.h"

#include "core/Strings.h"

#include <QEvent>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>

#include <map>
#include <memory>

namespace fr::ui {

namespace {
constexpr int TypeNameRole = Qt::UserRole + 1;

QListWidgetItem* createItem(const SelectableRoutePropertyTypeName& t) {
    auto* item = new QListWidgetItem(SelectRoutePropertyTypesForm::routePropertyTypeDisplayName(t.routePropertyType));
    item->setData(TypeNameRole, t.routePropertyType);
    item->setFlags((item->flags() | Qt::ItemIsUserCheckable) & ~Qt::ItemIsEditable);
    item->setCheckState(t.selected ? Qt::Checked : Qt::Unchecked);
    return item;
}
}  // namespace

void enableCheckOnClick(QListWidget* list) {
    // Remember the check state when the mouse is pressed; if the click didn't toggle it (click on the text, not
    // on the check box), toggle it like CheckedListBox.CheckOnClick.
    auto pressedState = std::make_shared<std::pair<QListWidgetItem*, Qt::CheckState>>(nullptr, Qt::Unchecked);
    QObject::connect(list, &QListWidget::itemPressed, list, [pressedState](QListWidgetItem* item) {
        *pressedState = {item, item ? item->checkState() : Qt::Unchecked};
    });
    QObject::connect(list, &QListWidget::itemClicked, list, [pressedState](QListWidgetItem* item) {
        if (item && pressedState->first == item && item->checkState() == pressedState->second)
            item->setCheckState(item->checkState() == Qt::Checked ? Qt::Unchecked : Qt::Checked);
        pressedState->first = nullptr;
    });
}

QString SelectRoutePropertyTypesForm::routePropertyTypeDisplayName(const QString& routePropertyTypeName) {
    static const std::map<QString, QString (*)()> names = {
        {QStringLiteral("Altitude"), &Strings::RoutePropertyName_Altitude},
        {QStringLiteral("AltitudeDifference"), &Strings::RoutePropertyName_AltitudeDifference},
        {QStringLiteral("AltitudeDifferenceFromStart"), &Strings::RoutePropertyName_AltitudeDifferenceFromStart},
        {QStringLiteral("Ascent"), &Strings::RoutePropertyName_Ascent},
        {QStringLiteral("AscentFromStart"), &Strings::RoutePropertyName_AscentFromStart},
        {QStringLiteral("AverageDirectionDeviationToNextLap"), &Strings::RoutePropertyName_AverageDirectionDeviationToNextLap},
        {QStringLiteral("AverageDirectionDeviationToNextLapFromStart"), &Strings::RoutePropertyName_AverageDirectionDeviationToNextLapFromStart},
        {QStringLiteral("AverageHeartRate"), &Strings::RoutePropertyName_AverageHeartRate},
        {QStringLiteral("AverageHeartRateFromStart"), &Strings::RoutePropertyName_AverageHeartRateFromStart},
        {QStringLiteral("AverageInclination"), &Strings::RoutePropertyName_AverageInclination},
        {QStringLiteral("AverageInclinationFromStart"), &Strings::RoutePropertyName_AverageInclinationFromStart},
        {QStringLiteral("AverageMapReadingTime"), &Strings::RoutePropertyName_AverageMapReadingTime},
        {QStringLiteral("AverageMapReadingTimeFromStart"), &Strings::RoutePropertyName_AverageMapReadingTimeFromStart},
        {QStringLiteral("AveragePaceWhenNotReadingMap"), &Strings::RoutePropertyName_AveragePaceWhenNotReadingMap},
        {QStringLiteral("AveragePaceWhenNotReadingMapFromStart"), &Strings::RoutePropertyName_AveragePaceWhenNotReadingMapFromStart},
        {QStringLiteral("AveragePaceWhenReadingMap"), &Strings::RoutePropertyName_AveragePaceWhenReadingMap},
        {QStringLiteral("AveragePaceWhenReadingMapFromStart"), &Strings::RoutePropertyName_AveragePaceWhenReadingMapFromStart},
        {QStringLiteral("AverageRoutePace"), &Strings::RoutePropertyName_AverageRoutePace},
        {QStringLiteral("AverageRoutePaceFromStart"), &Strings::RoutePropertyName_AverageRoutePaceFromStart},
        {QStringLiteral("AverageRouteSpeed"), &Strings::RoutePropertyName_AverageRouteSpeed},
        {QStringLiteral("AverageRouteSpeedFromStart"), &Strings::RoutePropertyName_AverageRouteSpeedFromStart},
        {QStringLiteral("AverageStraightLinePace"), &Strings::RoutePropertyName_AverageStraightLinePace},
        {QStringLiteral("AverageStraightLinePaceFromStart"), &Strings::RoutePropertyName_AverageStraightLinePaceFromStart},
        {QStringLiteral("AverageStraightLineSpeed"), &Strings::RoutePropertyName_AverageStraightLineSpeed},
        {QStringLiteral("AverageStraightLineSpeedFromStart"), &Strings::RoutePropertyName_AverageStraightLineSpeedFromStart},
        {QStringLiteral("AverageTimeBetweenMapReadings"), &Strings::RoutePropertyName_AverageTimeBetweenMapReadings},
        {QStringLiteral("AverageTimeBetweenMapReadingsFromStart"), &Strings::RoutePropertyName_AverageTimeBetweenMapReadingsFromStart},
        {QStringLiteral("CircleTimeAtEndOfSpan"), &Strings::RoutePropertyName_CircleTimeAtEndOfSpan},
        {QStringLiteral("CircleTimeAtEndOfSpanFromStart"), &Strings::RoutePropertyName_CircleTimeAtEndOfSpanFromStart},
        {QStringLiteral("CircleTimeAtStartOfSpan"), &Strings::RoutePropertyName_CircleTimeAtStartOfSpan},
        {QStringLiteral("CircleTimeAtStartOfSpanFromStart"), &Strings::RoutePropertyName_CircleTimeAtStartOfSpanFromStart},
        {QStringLiteral("CircleTimeBackward"), &Strings::RoutePropertyName_CircleTimeBackward},
        {QStringLiteral("CircleTimeForward"), &Strings::RoutePropertyName_CircleTimeForward},
        {QStringLiteral("Descent"), &Strings::RoutePropertyName_Descent},
        {QStringLiteral("DescentFromStart"), &Strings::RoutePropertyName_DescentFromStart},
        {QStringLiteral("Direction"), &Strings::RoutePropertyName_Direction},
        {QStringLiteral("DirectionDeviationToNextLap"), &Strings::RoutePropertyName_DirectionDeviationToNextLap},
        {QStringLiteral("ElapsedTime"), &Strings::RoutePropertyName_ElapsedTime},
        {QStringLiteral("ElapsedTimeFromStart"), &Strings::RoutePropertyName_ElapsedTimeFromStart},
        {QStringLiteral("HeartRate"), &Strings::RoutePropertyName_HeartRate},
        {QStringLiteral("ImageX"), &Strings::RoutePropertyName_ImageX},
        {QStringLiteral("ImageY"), &Strings::RoutePropertyName_ImageY},
        {QStringLiteral("Inclination"), &Strings::RoutePropertyName_Inclination},
        {QStringLiteral("LapNumber"), &Strings::RoutePropertyName_LapNumber},
        {QStringLiteral("Latitude"), &Strings::RoutePropertyName_Latitude},
        {QStringLiteral("Location"), &Strings::RoutePropertyName_Location},
        {QStringLiteral("Longitude"), &Strings::RoutePropertyName_Longitude},
        {QStringLiteral("MapReadingDuration"), &Strings::RoutePropertyName_MapReadingDuration},
        {QStringLiteral("MapReadingDurationFromStart"), &Strings::RoutePropertyName_MapReadingDurationFromStart},
        {QStringLiteral("MapReadingDurationInSpan"), &Strings::RoutePropertyName_MapReadingDurationInSpan},
        {QStringLiteral("MapReadingPercentage"), &Strings::RoutePropertyName_MapReadingPercentage},
        {QStringLiteral("MapReadingPercentageFromStart"), &Strings::RoutePropertyName_MapReadingPercentageFromStart},
        {QStringLiteral("MapReadingState"), &Strings::RoutePropertyName_MapReadingState},
        {QStringLiteral("MaxHeartRate"), &Strings::RoutePropertyName_MaxHeartRate},
        {QStringLiteral("MaxHeartRateFromStart"), &Strings::RoutePropertyName_MaxHeartRateFromStart},
        {QStringLiteral("MinHeartRate"), &Strings::RoutePropertyName_MinHeartRate},
        {QStringLiteral("MinHeartRateFromStart"), &Strings::RoutePropertyName_MinHeartRateFromStart},
        {QStringLiteral("NextMapReadingStart"), &Strings::RoutePropertyName_NextMapReadingStart},
        {QStringLiteral("NumberOfMapReadings"), &Strings::RoutePropertyName_NumberOfMapReadings},
        {QStringLiteral("NumberOfMapReadingsFromStart"), &Strings::RoutePropertyName_NumberOfMapReadingsFromStart},
        {QStringLiteral("Pace"), &Strings::RoutePropertyName_Pace},
        {QStringLiteral("PreviousMapReadingEnd"), &Strings::RoutePropertyName_PreviousMapReadingEnd},
        {QStringLiteral("RouteDistance"), &Strings::RoutePropertyName_RouteDistance},
        {QStringLiteral("RouteDistanceFromStart"), &Strings::RoutePropertyName_RouteDistanceFromStart},
        {QStringLiteral("RouteToStraightLine"), &Strings::RoutePropertyName_RouteToStraightLine},
        {QStringLiteral("RouteToStraightLineFromStart"), &Strings::RoutePropertyName_RouteToStraightLineFromStart},
        {QStringLiteral("Speed"), &Strings::RoutePropertyName_Speed},
        {QStringLiteral("StraightLineDistance"), &Strings::RoutePropertyName_StraightLineDistance},
        {QStringLiteral("StraightLineDistanceFromStart"), &Strings::RoutePropertyName_StraightLineDistanceFromStart},
        {QStringLiteral("Time"), &Strings::RoutePropertyName_Time},
    };
    const auto it = names.find(routePropertyTypeName);
    return it != names.end() ? it->second() : routePropertyTypeName;
}

SelectRoutePropertyTypesForm::SelectRoutePropertyTypesForm(const SelectableRoutePropertyTypeNameCollection& routePropertyTypes, QWidget* parent)
    : QDialog(parent) {
    setWindowTitle(tr("Select route property types"));
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);

    routePropertyTypeCheckboxList_ = new QListWidget(this);
    routePropertyTypeCheckboxList_->setSelectionMode(QAbstractItemView::SingleSelection);
    enableCheckOnClick(routePropertyTypeCheckboxList_);
    moveUp_ = new QPushButton(tr("Move &up"), this);
    moveDown_ = new QPushButton(tr("Move &down"), this);
    moveUp_->setFixedWidth(98);
    moveDown_->setFixedWidth(98);
    ok_ = new QPushButton(tr("OK"), this);
    cancel_ = new QPushButton(tr("Cancel"), this);
    ok_->setDefault(true);

    auto* side = new QVBoxLayout();
    side->addWidget(moveUp_);
    side->addWidget(moveDown_);
    side->addStretch();
    auto* top = new QHBoxLayout();
    top->addWidget(routePropertyTypeCheckboxList_, 1);
    top->addLayout(side);
    auto* buttons = new QHBoxLayout();
    buttons->addStretch();
    buttons->addWidget(ok_);
    buttons->addWidget(cancel_);
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->addLayout(top, 1);
    root->addLayout(buttons);

    setTabOrder(routePropertyTypeCheckboxList_, ok_);
    setTabOrder(ok_, cancel_);
    setTabOrder(cancel_, moveUp_);
    setTabOrder(moveUp_, moveDown_);

    connect(ok_, &QPushButton::clicked, this, &QDialog::accept);
    connect(cancel_, &QPushButton::clicked, this, &QDialog::reject);
    connect(moveUp_, &QPushButton::clicked, this, [this] { moveUp(selectedIndex()); });
    connect(moveDown_, &QPushButton::clicked, this, [this] { moveDown(selectedIndex()); });
    connect(routePropertyTypeCheckboxList_, &QListWidget::currentRowChanged, this, [this] { updateUI(); });
    routePropertyTypeCheckboxList_->installEventFilter(this);

    for (const auto& t : routePropertyTypes) routePropertyTypeCheckboxList_->addItem(createItem(t));
    routePropertyTypeCheckboxList_->setCurrentRow(-1);
    updateUI();
    resize(366, 608);
}

SelectableRoutePropertyTypeNameCollection SelectRoutePropertyTypesForm::routePropertyTypes() const {
    SelectableRoutePropertyTypeNameCollection result;
    for (int i = 0; i < routePropertyTypeCheckboxList_->count(); i++) {
        const QListWidgetItem* item = routePropertyTypeCheckboxList_->item(i);
        result.push_back({item->data(TypeNameRole).toString(), item->checkState() == Qt::Checked});
    }
    return result;
}

void SelectRoutePropertyTypesForm::setSelectedIndex(int index) { routePropertyTypeCheckboxList_->setCurrentRow(index); }
int SelectRoutePropertyTypesForm::selectedIndex() const { return routePropertyTypeCheckboxList_->currentRow(); }

void SelectRoutePropertyTypesForm::updateUI() {
    const int index = selectedIndex();
    moveUp_->setEnabled(index > 0);
    moveDown_->setEnabled(index < routePropertyTypeCheckboxList_->count() - 1 && index != -1);
}

void SelectRoutePropertyTypesForm::moveUp(int index) {
    if (index < 1) return;
    QListWidgetItem* item = routePropertyTypeCheckboxList_->takeItem(index);
    routePropertyTypeCheckboxList_->insertItem(index - 1, item);
    routePropertyTypeCheckboxList_->setCurrentRow(index - 1);
}

void SelectRoutePropertyTypesForm::moveDown(int index) {
    if (index < 0 || index > routePropertyTypeCheckboxList_->count() - 2) return;
    QListWidgetItem* item = routePropertyTypeCheckboxList_->takeItem(index);
    routePropertyTypeCheckboxList_->insertItem(index + 1, item);
    routePropertyTypeCheckboxList_->setCurrentRow(index + 1);
}

bool SelectRoutePropertyTypesForm::eventFilter(QObject* watched, QEvent* event) {
    if (watched == routePropertyTypeCheckboxList_ && event->type() == QEvent::KeyPress) {
        auto* e = static_cast<QKeyEvent*>(event);
        if ((e->modifiers() & Qt::ControlModifier) && e->key() == Qt::Key_Up) {
            moveUp(selectedIndex());
            return true;
        }
        if ((e->modifiers() & Qt::ControlModifier) && e->key() == Qt::Key_Down) {
            moveDown(selectedIndex());
            return true;
        }
    }
    return QDialog::eventFilter(watched, event);
}

}  // namespace fr::ui
