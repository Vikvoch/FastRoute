// Port of QuickRoute.UI.Forms.KmlPropertySelectorDialog ("KML properties").
//
// FastRoute: the dialog edits a plain mirror of the KmlProperties fields it touches (Values), so it does not
// depend on the exporter module at compile time; properties()/setProperties() convert to/from
// fr::exporters::KmlProperties when that header is available.
#pragma once

#include "core/Foundation.h"

#include <QDialog>

#include <memory>
#include <optional>
#include <vector>

#if __has_include("core/exporters/KmlProperties.h")
#include "core/exporters/KmlProperties.h"
#define FR_UI_HAVE_KML_PROPERTIES 1
#endif

class QCheckBox;
class QComboBox;
class QGroupBox;
class QLabel;
class QPushButton;

namespace fr::ui {

class KmlPropertySelectorDialog : public QDialog {
    Q_OBJECT
public:
    // Same numeric values as fr::exporters::KmlExportMapType / KmlExportRouteType / KmlExportReplayType /
    // KmlRouteAdaptationStyle.
    enum class MapType : int { None = 0, Map, MapAndRoute };
    enum class RouteType : int { None = 0, Monochrome, ColorCoded };
    enum class ReplayType : int { None = 0, Monochrome, ColorCoded };
    enum class RouteAdaptationStyle : int { NoAdaption = 0, AdaptToSessionMapImage, AdaptToDocumentMapImage };
    struct ReplayTail {
        std::optional<TimeSpan> startVisible;
        std::optional<TimeSpan> endVisible;
    };
    // Defaults as in the KmlProperties constructor.
    struct Values {
        MapType mapType = MapType::MapAndRoute;
        RouteType routeType = RouteType::None;
        ReplayType replayType = ReplayType::None;
        TimeSpan replayTimeInterval = TimeSpan(0, 0, 5);
        std::vector<ReplayTail> replayTails = {ReplayTail{TimeSpan(0), TimeSpan(0, 0, 60)}};
        RouteAdaptationStyle routeAdaptionStyle = RouteAdaptationStyle::NoAdaption;
        bool hasReplayTails() const { return !replayTails.empty(); }
    };

    explicit KmlPropertySelectorDialog(QWidget* parent = nullptr);
    explicit KmlPropertySelectorDialog(const Values& values, QWidget* parent = nullptr);

    Values values() const;
    void setValues(const Values& v);

#ifdef FR_UI_HAVE_KML_PROPERTIES
    explicit KmlPropertySelectorDialog(const std::shared_ptr<fr::exporters::KmlProperties>& properties, QWidget* parent = nullptr);
    // A new KmlProperties built from the controls (line/marker styles are defaults, like the original).
    std::shared_ptr<fr::exporters::KmlProperties> properties() const;
    void setProperties(const std::shared_ptr<fr::exporters::KmlProperties>& v);
    static Values toValues(const fr::exporters::KmlProperties& p);
    static std::shared_ptr<fr::exporters::KmlProperties> fromValues(const Values& v);
#endif

    QString dialogTitle() const { return windowTitle(); }
    void setDialogTitle(const QString& v) { setWindowTitle(v); }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void initializeComponent();
    void setPropertiesToControls(const Values& value);
    Values getPropertiesFromControls() const;
    void updateUI();

    bool updatingUINow_ = false;
    QGroupBox* mapFrame_ = nullptr;
    QCheckBox* includeMap_ = nullptr;
    QGroupBox* routeFrame_ = nullptr;
    QCheckBox* includeRoute_ = nullptr;
    QLabel* routeLineStyleLabel_ = nullptr;
    QComboBox* routeLineStyle_ = nullptr;
    QCheckBox* adaptRouteToMapImage_ = nullptr;
    QGroupBox* replayFrame_ = nullptr;
    QCheckBox* includeReplay_ = nullptr;
    QLabel* replayMarkerStyleLabel_ = nullptr;
    QComboBox* replayMarkerStyle_ = nullptr;
    QLabel* replayTimeIntervalLabel_ = nullptr;
    QComboBox* replayTimeInterval_ = nullptr;
    QCheckBox* replayTailVisible_ = nullptr;
    QComboBox* replayTailDuration_ = nullptr;
    QCheckBox* adaptReplayToMapImage_ = nullptr;
    QPushButton* ok_ = nullptr;
    QPushButton* cancel_ = nullptr;
};

}  // namespace fr::ui
