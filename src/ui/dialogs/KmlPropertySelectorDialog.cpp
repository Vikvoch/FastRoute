#include "ui/dialogs/KmlPropertySelectorDialog.h"

#include "core/Strings.h"

#include <QCheckBox>
#include <QComboBox>
#include <QEvent>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPushButton>
#include <QVBoxLayout>

#include <algorithm>
#include <type_traits>

namespace fr::ui {

namespace {

// double.ToString() (current culture, no group separators).
QString doubleToString(double v) {
    QLocale l;
    l.setNumberOptions(QLocale::OmitGroupSeparator);
    return l.toString(v, 'g', 15);
}

// double.TryParse (current culture); result is 0 on failure like the C# out parameter.
bool tryParseDouble(const QString& text, double& result) {
    bool ok = false;
    const QString s = text.trimmed();
    result = QLocale().toDouble(s, &ok);
    if (!ok) result = QLocale::c().toDouble(s, &ok);
    if (!ok) result = 0.0;
    return ok;
}

QWidget* indented(QWidget* w, int indent = 20) {
    auto* container = new QWidget();
    auto* l = new QHBoxLayout(container);
    l->setContentsMargins(indent, 0, 0, 0);
    l->addWidget(w);
    return container;
}

}  // namespace

KmlPropertySelectorDialog::KmlPropertySelectorDialog(QWidget* parent) : KmlPropertySelectorDialog(Values(), parent) {}

KmlPropertySelectorDialog::KmlPropertySelectorDialog(const Values& values, QWidget* parent) : QDialog(parent) {
    initializeComponent();
    setValues(values);
}

void KmlPropertySelectorDialog::initializeComponent() {
    setWindowTitle(tr("KML properties"));
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);

    // Map
    mapFrame_ = new QGroupBox(tr("Map"), this);
    includeMap_ = new QCheckBox(tr("Include &map"), mapFrame_);
    auto* mapLayout = new QVBoxLayout(mapFrame_);
    mapLayout->addWidget(includeMap_);

    // Route
    routeFrame_ = new QGroupBox(tr("Route"), this);
    includeRoute_ = new QCheckBox(tr("Include &route"), routeFrame_);
    routeLineStyleLabel_ = new QLabel(tr("Route line &style"), routeFrame_);
    routeLineStyle_ = new QComboBox(routeFrame_);
    routeLineStyle_->addItems({tr("Embedded in map, color-coded"), tr("Separate route line object, monochrome"),
                               tr("Separate route line object, color-coded")});
    routeLineStyleLabel_->setBuddy(routeLineStyle_);
    adaptRouteToMapImage_ = new QCheckBox(tr("&Adjust route line object to map image"), routeFrame_);
    auto* routeLayout = new QVBoxLayout(routeFrame_);
    routeLayout->addWidget(includeRoute_);
    routeLayout->addSpacing(4);
    routeLayout->addWidget(indented(routeLineStyleLabel_, 17));
    routeLayout->addWidget(indented(routeLineStyle_));
    routeLayout->addWidget(indented(adaptRouteToMapImage_));

    // Replay
    replayFrame_ = new QGroupBox(tr("Replay"), this);
    includeReplay_ = new QCheckBox(tr("Include re&play"), replayFrame_);
    replayMarkerStyleLabel_ = new QLabel(tr("Position mar&ker style"), replayFrame_);
    replayMarkerStyle_ = new QComboBox(replayFrame_);
    replayMarkerStyle_->addItems({tr("Monochrome"), tr("Color-coded")});
    replayMarkerStyleLabel_->setBuddy(replayMarkerStyle_);
    replayTimeIntervalLabel_ = new QLabel(tr("Time &interval in seconds"), replayFrame_);
    replayTimeInterval_ = new QComboBox(replayFrame_);
    replayTimeInterval_->setEditable(true);
    replayTimeInterval_->setInsertPolicy(QComboBox::NoInsert);
    replayTimeInterval_->addItems({tr("1"), tr("2"), tr("5"), tr("10"), tr("15"), tr("30"), tr("60")});
    replayTimeIntervalLabel_->setBuddy(replayTimeInterval_);
    replayTailVisible_ = new QCheckBox(tr("Show &tail, duration in seconds:"), replayFrame_);
    replayTailDuration_ = new QComboBox(replayFrame_);
    replayTailDuration_->setEditable(true);
    replayTailDuration_->setInsertPolicy(QComboBox::NoInsert);
    replayTailDuration_->addItems({tr("30"), tr("60"), tr("120"), tr("180"), tr("240"), tr("300"), tr("600"), tr("infinite")});
    replayTailDuration_->setMinimumWidth(99);
    adaptReplayToMapImage_ = new QCheckBox(tr("Adjust repla&y objects to map image"), replayFrame_);
    auto* tailPanel = new QWidget(replayFrame_);
    auto* tailLayout = new QHBoxLayout(tailPanel);
    tailLayout->setContentsMargins(20, 0, 0, 0);
    tailLayout->addWidget(replayTailVisible_);
    tailLayout->addWidget(replayTailDuration_, 1);
    auto* replayLayout = new QVBoxLayout(replayFrame_);
    replayLayout->addWidget(includeReplay_);
    replayLayout->addSpacing(4);
    replayLayout->addWidget(indented(replayMarkerStyleLabel_, 17));
    replayLayout->addWidget(indented(replayMarkerStyle_));
    replayLayout->addWidget(indented(replayTimeIntervalLabel_, 17));
    replayLayout->addWidget(indented(replayTimeInterval_));
    replayLayout->addWidget(tailPanel);
    replayLayout->addWidget(indented(adaptReplayToMapImage_));

    ok_ = new QPushButton(tr("OK"), this);
    cancel_ = new QPushButton(tr("Cancel"), this);
    ok_->setDefault(true);
    auto* buttons = new QHBoxLayout();
    buttons->addStretch();
    buttons->addWidget(ok_);
    buttons->addWidget(cancel_);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(8);
    root->addWidget(mapFrame_);
    root->addWidget(routeFrame_);
    root->addWidget(replayFrame_);
    root->addStretch();
    root->addLayout(buttons);

    setTabOrder(includeMap_, includeRoute_);
    setTabOrder(includeRoute_, routeLineStyle_);
    setTabOrder(routeLineStyle_, adaptRouteToMapImage_);
    setTabOrder(adaptRouteToMapImage_, includeReplay_);
    setTabOrder(includeReplay_, replayMarkerStyle_);
    setTabOrder(replayMarkerStyle_, replayTimeInterval_);
    setTabOrder(replayTimeInterval_, replayTailVisible_);
    setTabOrder(replayTailVisible_, replayTailDuration_);
    setTabOrder(replayTailDuration_, adaptReplayToMapImage_);
    setTabOrder(adaptReplayToMapImage_, ok_);
    setTabOrder(ok_, cancel_);

    connect(ok_, &QPushButton::clicked, this, &QDialog::accept);
    connect(cancel_, &QPushButton::clicked, this, &QDialog::reject);
    connect(includeRoute_, &QCheckBox::toggled, this, [this] { updateUI(); });
    connect(includeReplay_, &QCheckBox::toggled, this, [this] { updateUI(); });
    connect(includeMap_, &QCheckBox::toggled, this, [this] {
        if (!includeMap_->isChecked() && includeRoute_->isChecked() && routeLineStyle_->currentIndex() == 0)
            routeLineStyle_->setCurrentIndex(1);
        updateUI();
    });
    connect(routeLineStyle_, &QComboBox::currentIndexChanged, this, [this] { updateUI(); });
    connect(replayTailVisible_, &QCheckBox::toggled, this, [this] { updateUI(); });
    connect(adaptRouteToMapImage_, &QCheckBox::toggled, this, [this](bool c) { adaptReplayToMapImage_->setChecked(c); });
    connect(adaptReplayToMapImage_, &QCheckBox::toggled, this, [this](bool c) { adaptRouteToMapImage_->setChecked(c); });
    for (QComboBox* c : {replayTimeInterval_, replayTailDuration_}) {
        c->installEventFilter(this);
        if (c->lineEdit()) c->lineEdit()->installEventFilter(this);
    }

    resize(400, 524);
    setMinimumSize(400, 524);
    setMaximumSize(2000, std::max(524, sizeHint().height()));
}

bool KmlPropertySelectorDialog::eventFilter(QObject* watched, QEvent* event) {
    // replayTimeInterval_Leave / replayTailDuration_Leave
    if (event->type() == QEvent::FocusOut &&
        (watched == replayTimeInterval_ || watched == replayTimeInterval_->lineEdit() || watched == replayTailDuration_ ||
         watched == replayTailDuration_->lineEdit())) {
        updateUI();
    }
    return QDialog::eventFilter(watched, event);
}

KmlPropertySelectorDialog::Values KmlPropertySelectorDialog::values() const { return getPropertiesFromControls(); }

void KmlPropertySelectorDialog::setValues(const Values& v) {
    updatingUINow_ = true;
    setPropertiesToControls(v);
    updatingUINow_ = false;
    updateUI();
}

void KmlPropertySelectorDialog::setPropertiesToControls(const Values& value) {
    includeMap_->setChecked(value.mapType != MapType::None);
    includeRoute_->setChecked(value.routeType != RouteType::None || value.mapType == MapType::MapAndRoute);
    if (value.mapType == MapType::MapAndRoute) {
        routeLineStyle_->setCurrentIndex(0);
    } else {
        switch (value.routeType) {
            case RouteType::Monochrome: routeLineStyle_->setCurrentIndex(1); break;
            case RouteType::ColorCoded: routeLineStyle_->setCurrentIndex(2); break;
            default: routeLineStyle_->setCurrentIndex(0); break;
        }
    }
    adaptRouteToMapImage_->setChecked(value.routeAdaptionStyle != RouteAdaptationStyle::NoAdaption);
    adaptReplayToMapImage_->setChecked(value.routeAdaptionStyle != RouteAdaptationStyle::NoAdaption);
    includeReplay_->setChecked(value.replayType != ReplayType::None);
    switch (value.replayType) {
        case ReplayType::Monochrome: replayMarkerStyle_->setCurrentIndex(0); break;
        case ReplayType::ColorCoded: replayMarkerStyle_->setCurrentIndex(1); break;
        default: replayMarkerStyle_->setCurrentIndex(0); break;
    }
    replayTimeInterval_->setCurrentText(doubleToString(value.replayTimeInterval.totalSeconds()));
    replayTailVisible_->setChecked(value.hasReplayTails());
    if (value.hasReplayTails()) {
        replayTailDuration_->setCurrentText(value.replayTails[0].endVisible.has_value()
                                                ? doubleToString(value.replayTails[0].endVisible->totalSeconds())
                                                : Strings::Infinite());
    } else {
        replayTailDuration_->setCurrentText(QString());
    }
}

KmlPropertySelectorDialog::Values KmlPropertySelectorDialog::getPropertiesFromControls() const {
    Values p;
    p.mapType = includeMap_->isChecked() ? MapType::Map : MapType::None;
    if (includeRoute_->isChecked() && routeLineStyle_->currentIndex() == 0) p.mapType = MapType::MapAndRoute;
    if (!includeRoute_->isChecked()) {
        p.routeType = RouteType::None;
    } else {
        switch (routeLineStyle_->currentIndex()) {
            case 1: p.routeType = RouteType::Monochrome; break;
            case 2: p.routeType = RouteType::ColorCoded; break;
            default: p.routeType = RouteType::None; break;
        }
    }
    p.routeAdaptionStyle = (includeMap_->isChecked() && adaptRouteToMapImage_->isChecked()) ? RouteAdaptationStyle::AdaptToSessionMapImage
                                                                                          : RouteAdaptationStyle::NoAdaption;
    if (!includeReplay_->isChecked()) {
        p.replayType = ReplayType::None;
    } else {
        switch (replayMarkerStyle_->currentIndex()) {
            case 0: p.replayType = ReplayType::Monochrome; break;
            case 1: p.replayType = ReplayType::ColorCoded; break;
            default: p.replayType = ReplayType::None; break;
        }
        double result = 1.0;
        tryParseDouble(replayTimeInterval_->currentText(), result);
        result = std::max(0.1, std::min(3600.0, result));
        p.replayTimeInterval = TimeSpan(static_cast<int64_t>(result * 10000000.0));
        std::vector<ReplayTail> list;
        if (replayTailVisible_->isChecked()) {
            ReplayTail tail;
            tail.startVisible = TimeSpan(0);
            double result2 = 0.0;
            if (tryParseDouble(replayTailDuration_->currentText(), result2)) {
                result2 = std::max(0.1, std::min(3600.0, result2));
                tail.endVisible = TimeSpan(static_cast<int64_t>(result2 * 10000000.0));
            } else {
                tail.endVisible = std::nullopt;
            }
            list.push_back(tail);
        }
        p.replayTails = list;
    }
    return p;
}

void KmlPropertySelectorDialog::updateUI() {
    if (updatingUINow_) return;
    routeLineStyle_->setEnabled(includeRoute_->isChecked());
    routeLineStyleLabel_->setEnabled(includeRoute_->isChecked());
    replayMarkerStyle_->setEnabled(includeReplay_->isChecked());
    replayMarkerStyleLabel_->setEnabled(includeReplay_->isChecked());
    replayTimeInterval_->setEnabled(includeReplay_->isChecked());
    replayTimeIntervalLabel_->setEnabled(includeReplay_->isChecked());
    replayTailVisible_->setEnabled(includeReplay_->isChecked());
    replayTailDuration_->setEnabled(includeReplay_->isChecked() && replayTailVisible_->isChecked());
    const Values propertiesFromControls = getPropertiesFromControls();
    adaptRouteToMapImage_->setEnabled(includeMap_->isChecked() && includeRoute_->isChecked() &&
                                      propertiesFromControls.routeType != RouteType::None);
    adaptReplayToMapImage_->setEnabled(includeMap_->isChecked() && includeReplay_->isChecked());
    replayTailDuration_->setCurrentText(!propertiesFromControls.hasReplayTails()
                                            ? QString()
                                            : (propertiesFromControls.replayTails[0].endVisible.has_value()
                                                   ? doubleToString(propertiesFromControls.replayTails[0].endVisible->totalSeconds())
                                                   : Strings::Infinite()));
    if (propertiesFromControls.mapType == MapType::MapAndRoute) includeMap_->setChecked(true);
    if (propertiesFromControls.replayTimeInterval.totalSeconds() <= 0.0) replayTimeInterval_->setCurrentText(QStringLiteral("1"));
    if (replayTailVisible_->isChecked() && replayTailDuration_->currentText().isEmpty()) replayTailDuration_->setCurrentText(QStringLiteral("60"));
}

#ifdef FR_UI_HAVE_KML_PROPERTIES

namespace {
template <typename T>
auto& derefItem(T& x) {
    if constexpr (requires { *x; x.get(); })
        return *x;
    else
        return x;
}
template <typename T>
T makeItem() {
    if constexpr (requires { typename T::element_type; })
        return std::make_shared<typename T::element_type>();
    else
        return T{};
}
}  // namespace

KmlPropertySelectorDialog::KmlPropertySelectorDialog(const std::shared_ptr<fr::exporters::KmlProperties>& properties, QWidget* parent)
    : QDialog(parent) {
    initializeComponent();
    setProperties(properties ? properties : std::make_shared<fr::exporters::KmlProperties>());
}

std::shared_ptr<fr::exporters::KmlProperties> KmlPropertySelectorDialog::properties() const { return fromValues(values()); }

void KmlPropertySelectorDialog::setProperties(const std::shared_ptr<fr::exporters::KmlProperties>& v) {
    if (v) setValues(toValues(*v));
}

KmlPropertySelectorDialog::Values KmlPropertySelectorDialog::toValues(const fr::exporters::KmlProperties& p) {
    Values v;
    v.mapType = static_cast<MapType>(static_cast<int>(p.mapType()));
    v.routeType = static_cast<RouteType>(static_cast<int>(p.routeType()));
    v.replayType = static_cast<ReplayType>(static_cast<int>(p.replayType()));
    v.replayTimeInterval = p.replayTimeInterval();
    v.routeAdaptionStyle = static_cast<RouteAdaptationStyle>(static_cast<int>(p.routeAdaptionStyle()));
    v.replayTails.clear();
    for (const auto& t : p.replayTails()) {
        const auto& tail = derefItem(t);
        v.replayTails.push_back(ReplayTail{tail.startVisible(), tail.endVisible()});
    }
    return v;
}

std::shared_ptr<fr::exporters::KmlProperties> KmlPropertySelectorDialog::fromValues(const Values& v) {
    auto p = std::make_shared<fr::exporters::KmlProperties>();
    using MapT = std::decay_t<decltype(p->mapType())>;
    using RouteT = std::decay_t<decltype(p->routeType())>;
    using ReplayT = std::decay_t<decltype(p->replayType())>;
    using AdaptT = std::decay_t<decltype(p->routeAdaptionStyle())>;
    using TailList = std::decay_t<decltype(p->replayTails())>;
    p->setMapType(static_cast<MapT>(static_cast<int>(v.mapType)));
    p->setRouteType(static_cast<RouteT>(static_cast<int>(v.routeType)));
    p->setReplayType(static_cast<ReplayT>(static_cast<int>(v.replayType)));
    p->setReplayTimeInterval(v.replayTimeInterval);
    p->setRouteAdaptionStyle(static_cast<AdaptT>(static_cast<int>(v.routeAdaptionStyle)));
    TailList tails;
    for (const ReplayTail& t : v.replayTails) {
        auto item = makeItem<typename TailList::value_type>();
        derefItem(item).setStartVisible(t.startVisible);
        derefItem(item).setEndVisible(t.endVisible);
        tails.push_back(item);
    }
    p->setReplayTails(tails);
    return p;
}

#endif

}  // namespace fr::ui
