#include "ui/dialogs/ExportRouteDataDialog.h"

#include "ui/dialogs/SelectRoutePropertyTypesForm.h"

#include <QComboBox>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QPushButton>
#include <QVBoxLayout>

#include <algorithm>
#include <type_traits>

namespace fr::ui {

namespace {

bool tryParseDouble(const QString& text, double& result) {
    bool ok = false;
    const QString s = text.trimmed();
    result = QLocale().toDouble(s, &ok);
    if (!ok) result = QLocale::c().toDouble(s, &ok);
    if (!ok) result = 0.0;
    return ok;
}

QString doubleToString(double v) {
    QLocale l;
    l.setNumberOptions(QLocale::OmitGroupSeparator);
    return l.toString(v, 'g', 15);
}

}  // namespace

void ExportRouteDataDialog::initializeComponent() {
    setWindowTitle(tr("Export route data"));
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);

    label1_ = new QLabel(tr("Sampling &interval in seconds:"), this);
    samplingIntervalDropdown_ = new QComboBox(this);
    samplingIntervalDropdown_->setEditable(true);
    samplingIntervalDropdown_->setInsertPolicy(QComboBox::NoInsert);
    samplingIntervalDropdown_->addItems({tr("1"), tr("2"), tr("5"), tr("10"), tr("15"), tr("30"), tr("60")});
    label1_->setBuddy(samplingIntervalDropdown_);
    dataToInclude_ = new QLabel(tr("&Data to include:"), this);
    routePropertyTypeCheckboxList_ = new QListWidget(this);
    enableCheckOnClick(routePropertyTypeCheckboxList_);
    dataToInclude_->setBuddy(routePropertyTypeCheckboxList_);
    ok_ = new QPushButton(tr("OK"), this);
    cancel_ = new QPushButton(tr("Cancel"), this);
    ok_->setDefault(true);

    auto* buttons = new QHBoxLayout();
    buttons->addStretch();
    buttons->addWidget(ok_);
    buttons->addWidget(cancel_);
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(12, 9, 12, 12);
    root->setSpacing(3);
    root->addWidget(label1_);
    auto* dropdownRow = new QHBoxLayout();
    dropdownRow->setContentsMargins(3, 0, 0, 0);
    dropdownRow->addWidget(samplingIntervalDropdown_);
    root->addLayout(dropdownRow);
    root->addSpacing(12);
    root->addWidget(dataToInclude_);
    root->addWidget(routePropertyTypeCheckboxList_, 1);
    root->addSpacing(6);
    root->addLayout(buttons);

    setTabOrder(samplingIntervalDropdown_, routePropertyTypeCheckboxList_);
    setTabOrder(routePropertyTypeCheckboxList_, ok_);
    setTabOrder(ok_, cancel_);

    connect(ok_, &QPushButton::clicked, this, &QDialog::accept);
    connect(cancel_, &QPushButton::clicked, this, &QDialog::reject);
    samplingIntervalDropdown_->installEventFilter(this);
    if (samplingIntervalDropdown_->lineEdit()) samplingIntervalDropdown_->lineEdit()->installEventFilter(this);
    resize(457, 505);
}

ExportRouteDataDialog::ExportRouteDataDialog(const SelectableRoutePropertyTypeNameCollection& routePropertyTypes,
                                             const TimeSpan& samplingInterval, const DateTime& zeroTime, QWidget* parent)
    : QDialog(parent) {
    initializeComponent();
    samplingIntervalDropdown_->setCurrentText(doubleToString(samplingInterval.totalSeconds()));
    for (const auto& t : routePropertyTypes) {
        if (std::find(names_.begin(), names_.end(), t.routePropertyType) != names_.end()) continue;
        names_.push_back(t.routePropertyType);
        addItem(SelectRoutePropertyTypesForm::routePropertyTypeDisplayName(t.routePropertyType), t.selected);
    }
    zeroTime_ = zeroTime;
}

void ExportRouteDataDialog::addItem(const QString& text, bool selected) {
    auto* item = new QListWidgetItem(text);
    item->setFlags((item->flags() | Qt::ItemIsUserCheckable) & ~Qt::ItemIsEditable);
    item->setCheckState(selected ? Qt::Checked : Qt::Unchecked);
    routePropertyTypeCheckboxList_->addItem(item);
}

TimeSpan ExportRouteDataDialog::samplingInterval() const {
    double result = 0.0;
    if (tryParseDouble(samplingIntervalDropdown_->currentText(), result)) {
        if (result <= 0.0) result = 1.0;
        if (result > 3600.0) result = 3600.0;
        return TimeSpan(static_cast<int64_t>(10000000.0 * result));
    }
    return TimeSpan(0, 0, 1);
}

SelectableRoutePropertyTypeNameCollection ExportRouteDataDialog::routePropertyTypeNames() const {
    SelectableRoutePropertyTypeNameCollection result;
    const std::vector<bool> checked = checkedStates();
    for (size_t i = 0; i < names_.size() && i < checked.size(); i++) result.push_back({names_[i], checked[i]});
    return result;
}

std::vector<bool> ExportRouteDataDialog::checkedStates() const {
    std::vector<bool> result;
    for (int i = 0; i < routePropertyTypeCheckboxList_->count(); i++)
        result.push_back(routePropertyTypeCheckboxList_->item(i)->checkState() == Qt::Checked);
    return result;
}

void ExportRouteDataDialog::setItemChecked(int index, bool checked) {
    if (QListWidgetItem* item = routePropertyTypeCheckboxList_->item(index)) item->setCheckState(checked ? Qt::Checked : Qt::Unchecked);
}

int ExportRouteDataDialog::itemCount() const { return routePropertyTypeCheckboxList_->count(); }

bool ExportRouteDataDialog::eventFilter(QObject* watched, QEvent* event) {
    // samplingIntervalDropdown_Leave
    if (event->type() == QEvent::FocusOut && (watched == samplingIntervalDropdown_ || watched == samplingIntervalDropdown_->lineEdit())) {
        double result = 0.0;
        if (tryParseDouble(samplingIntervalDropdown_->currentText(), result)) {
            if (result <= 0.0) result = 1.0;
            if (result > 3600.0) result = 3600.0;
            samplingIntervalDropdown_->setCurrentText(doubleToString(result));
        } else {
            samplingIntervalDropdown_->setCurrentText(QStringLiteral("1"));
        }
    }
    return QDialog::eventFilter(watched, event);
}

#ifdef FR_UI_HAVE_EXPORT_ROUTE_DATA_SETTINGS

namespace {
template <typename T>
auto& derefItem(T& x) {
    if constexpr (requires { *x; x.get(); })
        return *x;
    else
        return x;
}
using SettingsCollection = std::decay_t<decltype(std::declval<fr::exporters::ExportRouteDataSettings&>().routePropertyTypes())>;
template <typename C>
struct CollectionTraits {
    using Collection = C;
};
template <typename C>
struct CollectionTraits<std::shared_ptr<C>> {
    using Collection = C;
};
using Collection = typename CollectionTraits<SettingsCollection>::Collection;
using Item = typename Collection::value_type;

QString itemToString(const Item& item) {
    const auto& x = derefItem(const_cast<Item&>(item));
    return x.toString();
}
}  // namespace

ExportRouteDataDialog::ExportRouteDataDialog(const std::shared_ptr<fr::exporters::ExportRouteDataSettings>& settings, QWidget* parent)
    : QDialog(parent) {
    initializeComponent();
    const auto settingsPtr = settings ? settings : std::make_shared<fr::exporters::ExportRouteDataSettings>();
    samplingIntervalDropdown_->setCurrentText(doubleToString(settingsPtr->samplingInterval().totalSeconds()));
    auto& collection = derefItem(settingsPtr->routePropertyTypes());
    std::vector<Item> added;
    for (auto& routePropertyType : collection) {
        bool contains = false;
        for (auto& a : added)
            if (derefItem(a).routePropertyType() == derefItem(routePropertyType).routePropertyType()) contains = true;
        if (contains) continue;
        added.push_back(routePropertyType);
        originalItems_.emplace_back(Item(routePropertyType));
        addItem(itemToString(routePropertyType), derefItem(routePropertyType).selected());
    }
    zeroTime_ = settingsPtr->zeroTime();
}

std::shared_ptr<fr::exporters::ExportRouteDataSettings> ExportRouteDataDialog::settings() const {
    auto result = std::make_shared<fr::exporters::ExportRouteDataSettings>();
    result->setZeroTime(zeroTime_);
    result->setSamplingInterval(samplingInterval());
    Collection collection;
    const std::vector<bool> checked = checkedStates();
    for (size_t i = 0; i < originalItems_.size() && i < checked.size(); i++) {
        Item item = std::any_cast<Item>(originalItems_[i]);
        // C#: new SelectableRoutePropertyType(item.RoutePropertyType, checked)
        if constexpr (requires { typename Item::element_type; }) item = std::make_shared<typename Item::element_type>(*item);
        derefItem(item).setSelected(checked[i]);
        collection.push_back(item);
    }
    if constexpr (requires { typename SettingsCollection::element_type; })
        result->setRoutePropertyTypes(std::make_shared<Collection>(collection));
    else
        result->setRoutePropertyTypes(collection);
    return result;
}

#endif

}  // namespace fr::ui
