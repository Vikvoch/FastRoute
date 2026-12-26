// Port of QuickRoute.UI.Main.
#include "ui/MainWindow.h"
#include "ui/Theme.h"

#include <QAbstractTableModel>
#include <QApplication>
#include <QStyledItemDelegate>
#include <QBuffer>
#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QDoubleSpinBox>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QRegularExpression>
#include <QProcess>
#include <QScrollBar>
#include <QStyle>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QBitmap>
#include <QSlider>
#include <QSplitter>
#include <QStandardPaths>
#include <QTableView>
#include <QTreeView>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

#include "core/AdjustedRoute.h"
#include "core/ApplicationSettings.h"
#include "core/ColorRange.h"
#include "core/ColorRangeIntervalSliderSettings.h"
#include "core/Document.h"
#include "core/DocumentSettings.h"
#include "core/ExternalRoutePropertyRetriever.h"
#include "core/FileFormatManager.h"
#include "core/Gradient.h"
#include "core/GraphicsUtil.h"
#include "core/JpegEncodingInfo.h"
#include "core/Lap.h"
#include "core/LapCollection.h"
#include "core/LapHistogramSettings.h"
#include "core/LapInfo.h"
#include "core/LapType.h"
#include "core/Map.h"
#include "core/PngEncodingInfo.h"
#include "core/QuickRouteFileFormat.h"
#include "core/Route.h"
#include "core/RouteLineSettings.h"
#include "core/Session.h"
#include "core/SessionCollection.h"
#include "core/UpdateInfo.h"
#include "core/SessionInfo.h"
#include "core/SessionPerson.h"
#include "core/SessionSettings.h"
#include "core/Strings.h"
#include "core/TiffEncodingInfo.h"
#include "core/Waypoint.h"
#include "core/WaypointAttributeString.h"
#include "core/actions/AddLapAction.h"
#include "core/actions/AddTimeOffsetToSessionAction.h"
#include "core/actions/CutRouteAction.h"
#include "core/actions/DeleteLapAction.h"
#include "core/actions/EditLapAction.h"
#include "core/actions/IAction.h"
#include "core/actions/TransformMapAction.h"
#include "core/actions/TrimRouteAndAddLapsAction.h"
#include "core/exporters/ColorRangeProperties.h"
#include "core/exporters/ImageExporterProperties.h"
#include "core/numeric/DoubleScaleCreator.h"
#include "core/numeric/IntConverter.h"
#include "core/numeric/IntScaleCreator.h"
#include "core/numeric/NumericConverter.h"
#include "core/numeric/TimeConverter.h"
#include "core/numeric/TimeScaleCreator.h"
#include "core/routeproperties/RouteProperties.h"
#include "core/routeproperties/RouteProperty.h"
#include "core/routeproperties/RoutePropertyCacheManager.h"
#include "core/routeproperties/RoutePropertyTypes.h"
#include "core/EventDatabase.h"
#include "io/QuickRouteJpegExtensionData.h"
#include "io/ImageLoader.h"
#include "ui/dialogs/AboutBox.h"
#include "ui/dialogs/AddSessionsForm.h"
#include "ui/dialogs/ColorChooser.h"
#include "ui/dialogs/ColorRangeIntervalEditor.h"
#include "ui/dialogs/AddEventForm.h"
#include "ui/dialogs/CreateNewForm.h"
#include "ui/dialogs/DatabaseSettingsForm.h"
#include "ui/dialogs/UploadEventForm.h"
#include "ui/dialogs/ExceptionMessageBox.h"
#include "ui/dialogs/ExportImageSizeAndQualitySelector.h"
#include "ui/dialogs/ExportImageSizeSelector.h"
#include "ui/dialogs/ExportRouteDataDialog.h"
#include "ui/dialogs/GradientEditor.h"
#include "ui/dialogs/ImageManipulator.h"
#include "ui/dialogs/KmlPropertySelectorDialog.h"
#include "ui/dialogs/OpenMultipleFilesInGoogleEarthDialog.h"
#include "ui/dialogs/SelectRoutePropertyTypesForm.h"
#include "ui/dialogs/SelectUICultureForm.h"
#include "ui/dialogs/TimeDialog.h"
#include "ui/widgets/ColorRangeIntervalSlider.h"
#include "ui/widgets/DragDropManager.h"
#include "ui/widgets/LapGridViewPrinter.h"
#include "ui/widgets/LineGraphControl.h"
#include "ui/widgets/ScrollableLabel.h"
#include "ui/UpdateChecker.h"

#include "core/ColorfulHistogram.h"
#include "core/DomainAttribute.h"
#include "core/LineGraph.h"
#include "core/exporters/ExportRouteDataSettings.h"
#include "core/exporters/GpxExporter.h"
#include "core/exporters/ImageExporter.h"
#include "core/exporters/KmlExporter.h"
#include "core/exporters/KmlMultipleFileExporterProperties.h"
#include "core/exporters/KmlMultipleFilesExporter.h"
#include "core/exporters/KmlProperties.h"
#include "core/exporters/RouteDataExporter.h"
#include "core/importers/ImportResult.h"
#include "core/importers/RouteFileFormat.h"
#include "core/importers/SupportedImportFormatManager.h"

namespace fr::ui {

namespace {

constexpr WaypointAttribute kColorCodingAttributes[] = {WaypointAttribute::Pace,     WaypointAttribute::Speed,
                                                        WaypointAttribute::HeartRate, WaypointAttribute::Altitude,
                                                        WaypointAttribute::DirectionDeviationToNextLap,
                                                        WaypointAttribute::MapReadingDuration};

// Util.GetNumericConverterFromWaypointAttribute
numeric::NumericConverterPtr getNumericConverterFromWaypointAttribute(WaypointAttribute wa) {
    switch (wa) {
        case WaypointAttribute::Pace:
        case WaypointAttribute::MapReadingDuration:
            return std::make_shared<numeric::TimeConverter>(numeric::TimeConverter::TimeConverterType::ElapsedTime);
        case WaypointAttribute::Speed:
            return std::make_shared<numeric::NumericConverter>();
        case WaypointAttribute::DirectionDeviationToNextLap: {
            auto c = std::make_shared<numeric::NumericConverter>();
            c->setNoOfDecimals(0);
            return c;
        }
        default:
            return std::make_shared<numeric::IntConverter>();
    }
}

QString gradientsFolder() {
    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath("Gradients");
}

// Util.GetGradientsInFolder
std::vector<GradientPtr> getGradientsInFolder(const QString& path) {
    std::vector<GradientPtr> result;
    QDir dir(path);
    if (!dir.exists()) return result;
    for (const QFileInfo& fi : dir.entryInfoList(QDir::Files, QDir::Name)) {
        if (GradientPtr g = Gradient::load(fi.absoluteFilePath())) result.push_back(g);
    }
    return result;
}

// Util.SaveGradientsToFolder
void saveGradientsToFolder(const std::vector<GradientPtr>& gradients, const QString& path) {
    QDir().mkpath(path);
    int i = 0;
    for (const auto& g : gradients) {
        QString base = g->name();
        base.replace(QRegularExpression(R"([\\/:*?"<>|])"), "_");
        if (base.isEmpty()) base = "Gradient";
        QString fileName = QDir(path).filePath(QString("%1_%2.gradient").arg(++i, 3, 10, QChar('0')).arg(base));
        g->save(fileName);
    }
}

// Util.PathShortener (PathCompactPathEx): shortens a path to at most 'length' characters.
QString pathShortener(const QString& path, int length) {
    const QString p = QDir::toNativeSeparators(path);
    if (p.length() <= length) return p;
    const int sep = p.lastIndexOf(QDir::separator());
    const QString fileName = sep >= 0 ? p.mid(sep) : p;
    const int keep = length - 3 - fileName.length();
    if (keep <= 0) return "..." + fileName.right(std::max(0, length - 3));
    return p.left(keep) + "..." + fileName;
}

QString routePropertyNameAndValueFormat(const QString& typeName) {
    const rp::RoutePropertyTypeInfo* info = rp::RoutePropertyTypes::find(typeName);
    QString fmt = info ? info->nameAndValueFormat() : QString();
    if (fmt.isEmpty() && typeName.contains("FromStart")) {
        const rp::RoutePropertyTypeInfo* info2 = rp::RoutePropertyTypes::find(QString(typeName).replace("FromStart", ""));
        if (info2) fmt = info2->nameAndValueFormat();
    }
    return fmt;
}

}  // namespace

// -----------------------------------------------------------------------------------------------
// Lap grid model (DataGridView in virtual mode)

// FastRoute: a tree model. Top-level rows are the laps (row = index in lapInfoList_, as before); each lap has
// one child row per lap property, shown as "name: value" across the whole width when the lap is expanded.
class LapGridModel : public QAbstractItemModel {
public:
    explicit LapGridModel(MainWindow* w) : QAbstractItemModel(w), w_(w) {}
    static constexpr quintptr kTopLevel = 0;  // internalId of lap rows; child rows store parent row + 1
    static constexpr int kDetailNameRole = Qt::UserRole + 1;   // detail row: property name
    static constexpr int kDetailValueRole = Qt::UserRole + 2;  // detail row: value with unit
    QModelIndex index(int row, int column, const QModelIndex& parent = {}) const override {
        if (row < 0 || column < 0 || column >= columns_) return {};
        if (!parent.isValid()) return row < rows_ ? createIndex(row, column, kTopLevel) : QModelIndex();
        if (parent.internalId() != kTopLevel || row >= detailCount(parent.row())) return {};
        return createIndex(row, column, static_cast<quintptr>(parent.row() + 1));
    }
    QModelIndex parent(const QModelIndex& child) const override {
        if (!child.isValid() || child.internalId() == kTopLevel) return {};
        return createIndex(static_cast<int>(child.internalId() - 1), 0, kTopLevel);
    }
    Qt::ItemFlags flags(const QModelIndex& idx) const override {
        if (!idx.isValid()) return Qt::NoItemFlags;
        if (idx.internalId() != kTopLevel) return Qt::ItemIsEnabled;  // detail lines are not selectable
        return Qt::ItemIsEnabled | Qt::ItemIsSelectable;
    }
    int detailCount(int row) const {
        const auto& list = w_->lapInfoList_;
        if (row < 0 || row >= static_cast<int>(list.size())) return 0;
        return static_cast<int>(list[static_cast<size_t>(row)]->getProperties().size());
    }
    QString detailText(int row, int column) const {
        const auto& list = w_->lapInfoList_;
        if (row < 0 || row >= static_cast<int>(list.size())) return QString();
        const auto props = list[static_cast<size_t>(row)]->getProperties();
        if (column < 0 || column >= static_cast<int>(props.size()) || !props[static_cast<size_t>(column)]) return QString();
        const QString value = rawCellText(row, column);
        const QString fmt = routePropertyNameAndValueFormat(props[static_cast<size_t>(column)]->typeName());
        if (!fmt.isEmpty() && props[static_cast<size_t>(column)]->typeName() != rp::BlankRouteProperty::staticTypeName())
            return fr::format(fmt, value);
        const QString header = column < static_cast<int>(headers_.size()) ? headers_[static_cast<size_t>(column)] : QString();
        return header.isEmpty() ? value : header + QStringLiteral(": ") + value;
    }
    void reset(int rows, int columns) {
        beginResetModel();
        rows_ = rows;
        columns_ = columns;
        headers_.assign(static_cast<size_t>(columns), QString());
        endResetModel();
    }
    void setHeader(int column, const QString& text) {
        if (column >= 0 && column < columns_) headers_[static_cast<size_t>(column)] = text;
    }
    void refresh() {
        if (rows_ > 0 && columns_ > 0) emit dataChanged(index(0, 0), index(rows_ - 1, columns_ - 1));
        emit headerDataChanged(Qt::Horizontal, 0, std::max(0, columns_ - 1));
    }
    int rowCount(const QModelIndex& parent = {}) const override {
        if (!parent.isValid()) return rows_;
        if (parent.internalId() != kTopLevel || parent.column() != 0) return 0;
        return detailCount(parent.row());
    }
    int columnCount(const QModelIndex& = {}) const override { return columns_; }
    // The value followed by its unit, taken from the property's "name: {0} unit" format ("1 989 m", "11:40 min/km").
    QString cellText(int row, int column) const {
        const QString value = rawCellText(row, column);
        const auto& list = w_->lapInfoList_;
        if (value.isEmpty() || value == QStringLiteral("-") || row < 0 || row >= static_cast<int>(list.size())) return value;
        if (row == static_cast<int>(list.size()) - 1 && column == 0) return value;
        const auto props = list[static_cast<size_t>(row)]->getProperties();
        if (column < 0 || column >= static_cast<int>(props.size()) || !props[static_cast<size_t>(column)]) return value;
        const QString fmt = routePropertyNameAndValueFormat(props[static_cast<size_t>(column)]->typeName());
        const int at = fmt.indexOf(QStringLiteral("{0}"));
        return at < 0 ? value : value + fmt.mid(at + 3);
    }
    QString rawCellText(int row, int column) const {
        const auto& list = w_->lapInfoList_;
        if (row < 0 || row >= static_cast<int>(list.size())) return QString();
        if (row == static_cast<int>(list.size()) - 1 && column == 0) return Strings::Total();
        const auto props = list[static_cast<size_t>(row)]->getProperties();
        if (column < 0 || column >= static_cast<int>(props.size()) || !props[static_cast<size_t>(column)]) return QString();
        const auto& p = props[static_cast<size_t>(column)];
        if (p->typeName() == rp::BlankRouteProperty::staticTypeName()) return "-";
        return p->toString();
    }
    QVariant data(const QModelIndex& idx, int role) const override {
        if (!idx.isValid()) return {};
        if (idx.internalId() != kTopLevel) {
            if (idx.column() != 0) return {};
            const QString text = detailText(static_cast<int>(idx.internalId() - 1), idx.row());
            const int colon = text.indexOf(QStringLiteral(": "));
            switch (role) {
                case Qt::DisplayRole: return text;
                case kDetailNameRole: return colon < 0 ? QString() : text.left(colon);
                case kDetailValueRole: return colon < 0 ? text : text.mid(colon + 2);
                default: return {};
            }
        }
        switch (role) {
            case Qt::DisplayRole:
                return cellText(idx.row(), idx.column());
            case Qt::TextAlignmentRole:
                return QVariant::fromValue(Qt::AlignRight | Qt::AlignVCenter);
            case Qt::FontRole: {
                if (idx.row() != rows_ - 1) return {};
                QFont f = w_->laps_->font();
                f.setBold(true);
                return f;
            }
            case Qt::ToolTipRole: {
                const auto& list = w_->lapInfoList_;
                if (idx.row() >= static_cast<int>(list.size())) return {};
                const auto props = list[static_cast<size_t>(idx.row())]->getProperties();
                if (idx.column() >= static_cast<int>(props.size()) || !props[static_cast<size_t>(idx.column())]) return {};
                const QString fmt = routePropertyNameAndValueFormat(props[static_cast<size_t>(idx.column())]->typeName());
                if (fmt.isEmpty()) return {};
                return fr::format(fmt, rawCellText(idx.row(), idx.column()));
            }
            default:
                return {};
        }
    }
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override {
        if (orientation == Qt::Horizontal && role == Qt::DisplayRole && section >= 0 && section < columns_)
            return headers_[static_cast<size_t>(section)];
        if (orientation == Qt::Horizontal && role == Qt::TextAlignmentRole)  // headers line up with the values
            return QVariant::fromValue((section == 0 ? Qt::AlignLeft : Qt::AlignRight) | Qt::AlignVCenter);
        return QAbstractItemModel::headerData(section, orientation, role);
    }

private:
    MainWindow* w_;
    int rows_ = 0;
    int columns_ = 0;
    std::vector<QString> headers_;
};

// Split times as a table: a detail row of an expanded lap shows the property name on the left and its value
// right-aligned under the last column.
class LapDetailDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter* p, const QStyleOptionViewItem& option, const QModelIndex& idx) const override {
        if (idx.internalId() == LapGridModel::kTopLevel) {
            QStyledItemDelegate::paint(p, option, idx);
            return;
        }
        QStyleOptionViewItem o = option;
        initStyleOption(&o, idx);
        o.text.clear();
        const QWidget* w = option.widget;
        QStyle* style = w ? w->style() : QApplication::style();
        style->drawControl(QStyle::CE_ItemViewItem, &o, p, w);
        const QRect r = option.rect.adjusted(6, 0, -6, 0);
        const QString name = idx.data(LapGridModel::kDetailNameRole).toString();
        const QString value = idx.data(LapGridModel::kDetailValueRole).toString();
        const QFontMetrics fm(option.font);
        const int valueWidth = fm.horizontalAdvance(value);
        p->save();
        p->setFont(option.font);
        p->setPen(theme::kMuted);
        p->drawText(QRect(r.left(), r.top(), std::max(0, r.width() - valueWidth - 12), r.height()), Qt::AlignLeft | Qt::AlignVCenter,
                    fm.elidedText(name, Qt::ElideRight, std::max(0, r.width() - valueWidth - 12)));
        p->setPen(theme::kInk);
        p->drawText(r, Qt::AlignRight | Qt::AlignVCenter, value);
        p->restore();
    }
};

// -----------------------------------------------------------------------------------------------
// Momentaneous info panel

// FastRoute: a compact status area ("Pace 5:52"), the name muted and the value in bold; wraps to more lines.
struct InfoChipText {
    QString name;
    QString value;
};
InfoChipText splitNameAndValue(const QString& format, const QString& value) {
    const int i = format.indexOf(QStringLiteral("{0}"));
    if (i < 0) return {QString(), fr::format(format, value)};
    QString name = format.left(i).trimmed();
    if (name.endsWith(':')) name.chop(1);
    return {name, value + format.mid(i + 3)};
}

class MomentaneousInfoPanel : public QWidget {
public:
    explicit MomentaneousInfoPanel(MainWindow* w) : QWidget(w), w_(w) {
        setContentsMargins(10, 3, 10, 3);
        QFont f = font();
        f.setPointSizeF(8.5);
        setFont(f);
        setContextMenuPolicy(Qt::CustomContextMenu);
        setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    }
    OptPL pl;
    int desiredHeight = 26;
    void setDesiredHeight(int h) {
        if (h == desiredHeight) return;
        desiredHeight = h;
        updateGeometry();
    }
    QSize sizeHint() const override { return QSize(100, desiredHeight); }
    QSize minimumSizeHint() const override { return QSize(0, 1); }
    static constexpr int padL = 0, padT = 1, padR = 0, padB = 1;  // around each item
    static constexpr int gap = 12;                                 // between items
    static constexpr int nameValueGap = 4;
    QFont valueFont() const {
        QFont f = font();
        f.setWeight(QFont::DemiBold);
        return f;
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter g(this);
        g.fillRect(rect(), theme::kSurface);
        g.setPen(theme::kBorder);
        g.drawLine(0, 0, width() - 1, 0);
        if (!w_->canvas_->currentSession()) return;
        g.setRenderHint(QPainter::Antialiasing);
        g.setRenderHint(QPainter::TextAntialiasing);
        const SessionPtr session = w_->canvas_->currentSession();
        const RoutePtr& route = session->route();
        const OptPL lapStart = pl ? route->getLapStartParameterizedLocation(*pl) : OptPL();
        const auto retriever = ExternalRoutePropertyRetriever(session->settings()).delegate();
        const QFont nameFont = font(), boldFont = valueFont();
        const QFontMetrics fmName(nameFont);
        for (const auto& type : w_->applicationSettings_->momentaneousInfoPropertyTypes()) {
            if (!type.selected) continue;
            const auto it = std::find_if(w_->momentaneousInfoLabelRectangles_.begin(), w_->momentaneousInfoLabelRectangles_.end(),
                                         [&](const auto& p) { return p.first == type.routePropertyType; });
            if (it == w_->momentaneousInfoLabelRectangles_.end()) continue;
            QString fmt = routePropertyNameAndValueFormat(type.routePropertyType);
            QString value;
            if (pl) {
                rp::RoutePropertyPtr property;
                try {
                    property = rp::RoutePropertyTypes::create(type.routePropertyType, session, rp::RouteLocations(lapStart, pl), retriever);
                } catch (const std::exception&) {
                }
                if (property) {
                    fmt = routePropertyNameAndValueFormat(property->typeName());
                    if (fmt.isEmpty()) fmt = property->typeName() + ": {0}";
                    if (!rp::isNull(property->value())) value = property->toString();
                }
            }
            if (fmt.isEmpty()) fmt = type.routePropertyType + ": {0}";
            // Without a value, show a dash instead of the unit.
            const InfoChipText text = value.isEmpty() ? InfoChipText{splitNameAndValue(fmt, QString()).name, QStringLiteral("–")}
                                                      : splitNameAndValue(fmt, value);
            const QRect r = it->second;
            int x = r.left();
            if (!text.name.isEmpty()) {
                g.setFont(nameFont);
                g.setPen(theme::kMuted);
                g.drawText(QRect(x, r.top(), r.width(), r.height()), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextDontClip, text.name);
                x += fmName.horizontalAdvance(text.name) + nameValueGap;
            }
            g.setFont(boldFont);
            g.setPen(pl ? theme::kInk : theme::kMuted);
            g.drawText(QRect(x, r.top(), r.right() - x + 1, r.height()), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextDontClip, text.value);
        }
    }

private:
    MainWindow* w_;
};

// -----------------------------------------------------------------------------------------------
// Lap histogram panel

class LapHistogramPanel : public QWidget {
public:
    explicit LapHistogramPanel(MainWindow* w) : QWidget(w), w_(w) { setContentsMargins(0, 2, 6, 2); }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter g(this);
        g.fillRect(rect(), theme::kSurface);
        if (w_->lapHistogram_) {
            const QMargins m = contentsMargins();
            const QRectF r(m.left(), m.top(), width() - m.left() - m.right(), height() - m.top() - m.bottom());
            // Themed copy: the exported histogram image keeps the original look.
            ColorfulHistogram h = *w_->lapHistogram_;
            QFont f = font();
            f.setPointSizeF(8.0);
            h.setFont(f);
            h.setFontColor(theme::kMuted);
            h.setBackColor(theme::kSurface);
            h.setHistogramBackColor(theme::kSurface);
            h.setBorderPen(QPen(theme::kBorder, 1.0));
            h.setGridPen(QPen(theme::kSubtle, 1.0));
            // On screen, values outside the color range are left out: piled into the edge bins they set the scale
            // and squash every other bar flat. Percentages stay relative to the whole lap.
            h.setIncludeOutOfRangeValues(false);
            h.setAdaptiveYAxisDecimals(true);
            h.draw(g, r);
        }
    }

private:
    MainWindow* w_;
};

// -----------------------------------------------------------------------------------------------
// Construction

MainWindow::MainWindow(const ApplicationSettingsPtr& applicationSettings, QWidget* parent)
    : QMainWindow(parent), applicationSettings_(applicationSettings ? applicationSettings : std::make_shared<ApplicationSettings>()) {
    startingUpNow_ = true;
    cacheManager_ = std::make_shared<rp::RoutePropertyCacheManager>();
    updateChecker_ = new UpdateChecker(applicationSettings_, this);
    initializeComponent();

    toolStripZoom_->setCurrentText("100 %");
    gradientAlphaAdjustment_->setRange(-10, 10);
    {
        const QSignalBlocker b1(colorCodingAttributes_), b2(secondaryColorCodingAttributes_);
        for (WaypointAttribute a : kColorCodingAttributes) colorCodingAttributes_->addItem(WaypointAttributeString(a).name(), static_cast<int>(a));
        colorCodingAttributes_->setCurrentIndex(0);
        secondaryColorCodingAttributes_->addItem(WaypointAttributeString(std::nullopt).name(), -1);
        for (WaypointAttribute a : kColorCodingAttributes)
            secondaryColorCodingAttributes_->addItem(WaypointAttributeString(a).name(), static_cast<int>(a));
        secondaryColorCodingAttributes_->setCurrentIndex(0);
    }
    routeLineWidth_->setDecimals(1);
    routeLineMaskWidth_->setDecimals(1);
    updateUI();
    updateRecentDocumentsListInMenu();
    startingUpNow_ = false;

    // Window state persistence (FastRoute; the original always started maximized).
    const QSize size = applicationSettings_->windowSize();
    if (size.width() > 100 && size.height() > 100) {
        resize(size);
        move(applicationSettings_->windowLocation());
    } else {
        resize(1024, 600);
    }
}

MainWindow::~MainWindow() = default;

QAbstractItemView* MainWindow::lapGrid() const { return laps_; }

QAction* MainWindow::makeAction(const QString& iconName, bool checkable) {
    auto* a = new QAction(this);
    if (!iconName.isEmpty()) a->setIcon(theme::legacyIcon(iconName));
    a->setCheckable(checkable);
    return a;
}

void MainWindow::initializeComponent() {
    setWindowIcon(QIcon(":/FastRoute.ico"));
    setAcceptDrops(true);

    // ---- Header bar: logo, file actions, tools, zoom and view toggles in one row. FastRoute has no text
    // menus: every menu command is reachable from a button or a button's drop-down.
    header_ = new QWidget(this);
    header_->setObjectName("header");
    header_->setAttribute(Qt::WA_StyledBackground, true);
    auto* headerLayout = new QHBoxLayout(header_);
    headerLayout->setContentsMargins(10, 4, 10, 4);
    headerLayout->setSpacing(8);
    auto* logo = new QLabel(header_);
    logo->setObjectName("logo");
    logo->setPixmap(QIcon(":/logo/mark.svg").pixmap(QSize(26, 26), qApp->devicePixelRatio()));
    auto* wordmark = new QLabel(QStringLiteral("FastRoute"), header_);
    wordmark_ = wordmark;
    wordmark->setObjectName("wordmark");
    headerLayout->addWidget(logo);
    headerLayout->addWidget(wordmark);
    headerLayout->addSpacing(6);
    // The menus are kept (their actions carry the shortcuts and texts) but are not shown as a menu bar.
    menuBar_ = new QMenuBar(header_);
    menuBar_->setNativeMenuBar(false);
    menuBar_->hide();

    // ---- Menus
    menuFile_ = menuBar_->addMenu(QString());
    menuFileNew_ = makeAction("menuFileNew");
    menuFileNew_->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_N));
    menuFileAddEvent_ = makeAction(QString());
    menuFileAddEvent_->setIcon(theme::icon("event"));
    menuFileAddEvent_->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_N));
    menuFileOpen_ = makeAction("menuFileOpen");
    menuFileOpen_->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_O));
    menuFileSave_ = makeAction("menuFileSave");
    menuFileSave_->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_S));
    menuFileSaveAs_ = makeAction(QString());
    menuFileSaveAs_->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_S));
    menuFile_->addAction(menuFileNew_);
    menuFile_->addAction(menuFileAddEvent_);
    menuFile_->addAction(menuFileOpen_);
    menuFile_->addAction(menuFileSave_);
    menuFile_->addAction(menuFileSaveAs_);
    menuFileExport_ = menuFile_->addMenu(QString());
    menuFileExport_->setIcon(theme::icon("export"));
    menuFileExportImage_ = makeAction(QString());
    menuFileExportImage_->setIcon(theme::icon("image"));
    menuFileExportImage_->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_I));
    menuFileExportGPX_ = makeAction(QString());
    menuFileExportGPX_->setIcon(theme::icon("gpx"));
    menuFileExportGPX_->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_G));
    menuFileExportKMZ_ = makeAction(QString());
    menuFileExportKMZ_->setIcon(theme::icon("kmz"));
    menuFileExportKMZ_->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_K));
    menuFileExportRouteData_ = makeAction(QString());
    menuFileExportRouteData_->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_D));
    menuFileExport_->addActions({menuFileExportImage_, menuFileExportGPX_, menuFileExportKMZ_, menuFileExportRouteData_});
    menuFileImportSessions_ = makeAction(QString());
    menuFileImportSessions_->setVisible(false);  // menuFileImportSessions.Visible = False (resx)
    menuFile_->addAction(menuFileImportSessions_);
    menuFileRecentDocumentsSeparator_ = menuFile_->addSeparator();
    menuFileSeparator1_ = menuFile_->addSeparator();
    menuFileExit_ = makeAction(QString());
    menuFile_->addAction(menuFileExit_);

    menuEdit_ = menuBar_->addMenu(QString());
    menuEditUndo_ = makeAction("menuEditUndo");
    menuEditUndo_->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Z));
    menuEditRedo_ = makeAction("menuEditRedo");
    menuEditRedo_->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Y));
    menuEdit_->addAction(menuEditUndo_);
    menuEdit_->addAction(menuEditRedo_);
    menuEditSeparator1_ = menuEdit_->addSeparator();
    menuEditChangeStartTime_ = makeAction(QString());
    menuEditChangeStartTime_->setIcon(theme::icon("clock"));
    menuEdit_->addAction(menuEditChangeStartTime_);

    menuView_ = menuBar_->addMenu(QString());
    menuViewRightPanelVisible_ = makeAction("menuViewRightPanelVisible", true);
    menuViewRightPanelVisible_->setChecked(true);
    menuViewRightPanelVisible_->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_R));
    menuViewBottomPanelVisible_ = makeAction("menuViewBottomPanelVisible", true);
    menuViewBottomPanelVisible_->setChecked(true);
    menuViewBottomPanelVisible_->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_B));
    menuView_->addActions({menuViewRightPanelVisible_, menuViewBottomPanelVisible_});

    menuTools_ = menuBar_->addMenu(QString());
    menuToolsOpenInGoogleEarth_ = makeAction("menuToolsOpenInGoogleEarth");
    menuToolsOpenInGoogleEarth_->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_E));
    menuToolsOpenMultipleFilesInGoogleEarth_ = makeAction(QString());
    menuToolsOpenMultipleFilesInGoogleEarth_->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_E));
    menuTools_->addActions({menuToolsOpenInGoogleEarth_, menuToolsOpenMultipleFilesInGoogleEarth_});

    menuSettings_ = menuBar_->addMenu(QString());
    menuSettingsLanguage_ = makeAction(QString());
    menuSettingsLanguage_->setIcon(theme::icon("language"));
    menuSettings_->addAction(menuSettingsLanguage_);
    menuSettingsDatabase_ = makeAction(QString());
    menuSettingsDatabase_->setIcon(theme::icon("open"));
    menuSettings_->addAction(menuSettingsDatabase_);

    menuHelp_ = menuBar_->addMenu(QString());
    menuHelpHelp_ = makeAction("menuHelpHelp");
    menuHelpHelp_->setShortcut(QKeySequence(Qt::Key_F1));
    menuHelpWhatsNew_ = makeAction(QString());
    menuHelpReportProblem_ = makeAction(QString());
    menuHelpAbout_ = makeAction(QString());
    menuHelpCheckForUpdates_ = makeAction(QString());
    menuHelpCheckForUpdates_->setIcon(theme::icon("update"));
    menuHelp_->addAction(menuHelpHelp_);
    menuHelp_->addAction(menuHelpWhatsNew_);
    menuHelp_->addAction(menuHelpReportProblem_);
    menuHelp_->addSeparator();
    menuHelp_->addAction(menuHelpCheckForUpdates_);
    menuHelp_->addAction(menuHelpAbout_);

    // Without a visible menu bar the menu actions must belong to the window for their shortcuts to work.
    addActions({menuFileNew_, menuFileAddEvent_, menuFileOpen_, menuFileSave_, menuFileSaveAs_, menuFileExportImage_, menuFileExportGPX_, menuFileExportKMZ_,
                menuFileExportRouteData_, menuEditUndo_, menuEditRedo_, menuViewRightPanelVisible_,
                menuViewBottomPanelVisible_, menuToolsOpenInGoogleEarth_, menuToolsOpenMultipleFilesInGoogleEarth_, menuHelpHelp_});

    // Drop-down menus of the header buttons.
    // Each starts with the button's own command; recent documents follow the separator.
    auto* newMenu = new QMenu(this);
    newMenu->addAction(menuFileNew_);
    newMenu->addAction(menuFileAddEvent_);
    recentDocumentsMenu_ = new QMenu(this);
    recentDocumentsMenu_->addAction(menuFileOpen_);
    recentDocumentsMenu_->addSeparator();
    auto* saveMenu = new QMenu(this);
    saveMenu->addAction(menuFileSave_);
    saveMenu->addAction(menuFileSaveAs_);
    auto* googleEarthMenu = new QMenu(this);
    googleEarthMenu->addAction(menuToolsOpenInGoogleEarth_);
    googleEarthMenu->addAction(menuToolsOpenMultipleFilesInGoogleEarth_);
    auto* settingsMenu = new QMenu(this);
    settingsMenu->addAction(menuSettingsLanguage_);
    settingsMenu->addAction(menuSettingsDatabase_);
    settingsMenu->addSeparator();
    settingsMenu->addAction(menuFileExit_);
    const auto attachMenu = [](QToolBar* bar, QAction* action, QMenu* menu) {
        if (auto* b = qobject_cast<QToolButton*>(bar->widgetForAction(action))) {
            b->setMenu(menu);
            b->setPopupMode(QToolButton::MenuButtonPopup);
        }
    };

    // ---- File actions, Export, Undo/Redo and start time
    const QSize headerIconSize(20, 20);
    toolStrip_ = new QToolBar(header_);
    toolStrip_->setObjectName("toolStrip");
    toolStrip_->setIconSize(headerIconSize);
    toolStripNew_ = makeAction("toolStripNew");
    toolStripOpen_ = makeAction("toolStripOpen");
    toolStripSave_ = makeAction("toolStripSave");
    toolStripUndo_ = makeAction("toolStripUndo");
    toolStripRedo_ = makeAction("toolStripRedo");
    toolStrip_->addActions({toolStripNew_, toolStripOpen_, toolStripSave_});
    attachMenu(toolStrip_, toolStripNew_, newMenu);
    attachMenu(toolStrip_, toolStripOpen_, recentDocumentsMenu_);
    attachMenu(toolStrip_, toolStripSave_, saveMenu);
    exportButton_ = new QToolButton(toolStrip_);
    exportButton_->setObjectName("exportButton");
    exportButton_->setIcon(theme::icon("export"));
    exportButton_->setIconSize(headerIconSize);
    exportButton_->setPopupMode(QToolButton::InstantPopup);
    exportButton_->setMenu(menuFileExport_);
    toolStrip_->addWidget(exportButton_);
    toolStrip_->addSeparator();
    manipulateMap_ = new QAction(theme::icon("crop"), QString(), this);
    manipulateMap_->setObjectName("manipulateMap");
    toolStrip_->addActions({toolStripUndo_, toolStripRedo_, menuEditChangeStartTime_, manipulateMap_});
    // The event.json in the document's folder (editing creates it if there is none) and the document's files.
    editEvent_ = new QAction(theme::icon("edit"), QString(), this);
    editEvent_->setObjectName("editEvent");
    uploadEvent_ = new QAction(theme::icon("upload"), QString(), this);
    uploadEvent_->setObjectName("uploadEvent");
    toolStrip_->addActions({editEvent_, uploadEvent_});
    headerLayout->addWidget(toolStrip_);

    // ---- Map tools as one segmented group (the zoom tools are replaced by the zoom buttons)
    toolGroup_ = new QToolBar(header_);
    toolGroup_->setObjectName("segmented");
    toolGroup_->setIconSize(headerIconSize);
    toolStripToolPointer_ = makeAction("toolStripToolPointer", true);
    toolStripToolAdjustRoute_ = makeAction("toolStripToolAdjustRoute", true);
    toolStripToolAdjustRoute_->setChecked(true);
    toolStripToolLap_ = makeAction("toolStripToolLap", true);
    toolStripToolCut_ = makeAction("toolStripToolCut", true);
    toolStripToolZoomIn_ = makeAction("toolStripToolZoomIn", true);
    toolStripToolZoomOut_ = makeAction("toolStripToolZoomOut", true);
    toolGroup_->addActions({toolStripToolPointer_, toolStripToolAdjustRoute_, toolStripToolLap_, toolStripToolCut_});
    headerLayout->addWidget(toolGroup_);

    // ---- Zoom
    zoomGroup_ = new QFrame(header_);
    zoomGroup_->setObjectName("zoomGroup");
    zoomGroup_->setAttribute(Qt::WA_StyledBackground, true);
    auto* zoomLayout = new QHBoxLayout(zoomGroup_);
    zoomLayout->setContentsMargins(3, 3, 3, 3);
    zoomLayout->setSpacing(2);
    const auto zoomButton = [this](const QString& icon) {
        auto* b = new QToolButton(zoomGroup_);
        b->setIcon(theme::icon(icon));
        b->setIconSize(QSize(18, 18));
        return b;
    };
    zoomOutButton_ = zoomButton("minus");
    toolStripZoom_ = new QComboBox(zoomGroup_);
    toolStripZoom_->setEditable(true);
    toolStripZoom_->addItems({"50 %", "75 %", "100 %", "125 %", "150 %", "200 %"});
    toolStripZoom_->setFixedWidth(82);
    toolStripZoom_->lineEdit()->setAlignment(Qt::AlignCenter);
    toolStripZoom_->installEventFilter(this);
    zoomInButton_ = zoomButton("plus");
    zoomFitButton_ = zoomButton("fit");
    zoomLayout->addWidget(zoomOutButton_);
    zoomLayout->addWidget(toolStripZoom_);
    zoomLayout->addWidget(zoomInButton_);
    zoomLayout->addWidget(zoomFitButton_);
    headerLayout->addWidget(zoomGroup_);
    headerLayout->addStretch(1);

    // ---- Google Earth, panel toggles, settings and help
    viewBar_ = new QToolBar(header_);
    viewBar_->setObjectName("viewBar");
    viewBar_->setIconSize(headerIconSize);
    toolStripOpenInGoogleEarth_ = makeAction("toolStripOpenInGoogleEarth");
    viewBar_->addAction(toolStripOpenInGoogleEarth_);
    attachMenu(viewBar_, toolStripOpenInGoogleEarth_, googleEarthMenu);
    tstSeparator4_ = viewBar_->addSeparator();
    toolStripRightPanelVisible_ = makeAction("toolStripRightPanelVisible", true);
    toolStripRightPanelVisible_->setChecked(true);
    toolStripBottomPanelVisible_ = makeAction("toolStripBottomPanelVisible", true);
    toolStripBottomPanelVisible_->setChecked(true);
    viewBar_->addActions({toolStripRightPanelVisible_, toolStripBottomPanelVisible_});
    tstToolsSeparator_ = viewBar_->addSeparator();
    settingsButton_ = new QToolButton(viewBar_);
    settingsButton_->setObjectName("settingsButton");
    settingsButton_->setIcon(theme::icon("gear"));
    settingsButton_->setPopupMode(QToolButton::InstantPopup);
    settingsButton_->setMenu(settingsMenu);
    viewBar_->addWidget(settingsButton_);
    helpButton_ = new QToolButton(viewBar_);
    helpButton_->setObjectName("helpButton");
    helpButton_->setIcon(theme::icon("help"));
    helpButton_->setPopupMode(QToolButton::InstantPopup);
    helpButton_->setMenu(menuHelp_);
    viewBar_->addWidget(helpButton_);
    headerLayout->addWidget(viewBar_);
    for (QToolBar* b : {toolGroup_, viewBar_}) b->setSizePolicy(QSizePolicy::Fixed, b->sizePolicy().verticalPolicy());
    setMenuWidget(header_);

    // ---- Route style controls (the QuickRoute route appearance tool strip)
    colorCodingAttributes_ = new QComboBox(this);
    colorCodingAttributes_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    colorCodingAttributes_->setMinimumContentsLength(8);
    colorRangeStartValue_ = new QLineEdit(this);
    colorRangeStartValue_->setFixedWidth(64);
    colorRangeStartValue_->setAlignment(Qt::AlignCenter);
    colorRangeIntervalSlider_ = new ColorRangeIntervalSlider(this);
    colorRangeIntervalSlider_->setMinimumWidth(120);
    colorRangeIntervalSlider_->setFixedHeight(34);
    colorRangeEndValue_ = new QLineEdit(this);
    colorRangeEndValue_->setFixedWidth(64);
    colorRangeEndValue_->setAlignment(Qt::AlignCenter);
    colorRangeIntervalButton_ = makeAction("colorRangeIntervalButton");
    toolStripAutoAdjustColorRangeInterval_ = makeAction("toolStripAutoAdjustColorRangeInterval", true);
    gradientAlphaAdjustment_ = new QSlider(Qt::Horizontal, this);
    gradientAlphaAdjustment_->setMinimumWidth(70);
    gradientAlphaAdjustment_->installEventFilter(this);
    const auto caption = [this] {
        auto* l = new QLabel(this);
        l->setObjectName("caption");
        return l;
    };
    routeLineWidthLabel_ = caption();
    routeLineWidth_ = new QDoubleSpinBox(this);
    routeLineWidth_->setRange(0, 100);
    routeLineWidth_->setFixedWidth(72);
    routeLineMaskVisible_ = makeAction("routeLineMaskVisible", true);
    routeLineMaskWidth_ = new QDoubleSpinBox(this);
    routeLineMaskWidth_->setRange(0, 100);
    routeLineMaskWidth_->setFixedWidth(72);
    routeLineMaskColorButton_ = makeAction("routeLineMaskColorButton");
    secondaryColorCodingAttributeLabel_ = caption();
    secondaryColorCodingAttributes_ = new QComboBox(this);
    secondaryColorCodingAttributes_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    secondaryColorCodingAttributes_->setMinimumContentsLength(8);
    smoothingIntervalLengthLabel_ = caption();
    smoothingIntervalLength_ = new QLineEdit(this);
    smoothingIntervalLength_->setFixedWidth(72);
    circleTimeRadiusLabel_ = caption();
    circleTimeRadius_ = new QLineEdit(this);
    circleTimeRadius_->setFixedWidth(72);
    colorCodingAttributesLabel_ = caption();
    gradientAlphaAdjustmentLabel_ = caption();
    for (QLineEdit* e : {colorRangeStartValue_, colorRangeEndValue_, smoothingIntervalLength_, circleTimeRadius_}) e->installEventFilter(this);
    const auto actionButton = [this](QAction* a, bool withText) {
        auto* b = new QToolButton(this);
        b->setDefaultAction(a);
        b->setIconSize(QSize(18, 18));
        b->setToolButtonStyle(withText ? Qt::ToolButtonTextBesideIcon : Qt::ToolButtonIconOnly);
        return b;
    };

    // ---- Content
    constexpr int kGap = 6;  // space between cards and around the content
    auto* central = new QWidget(this);
    central->setObjectName("central");
    auto* centralLayout = new QVBoxLayout(central);
    centralLayout->setContentsMargins(0, 0, 0, 0);
    centralLayout->setSpacing(0);
    auto* content = new QWidget(central);
    auto* contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(kGap, kGap, kGap, kGap);
    contentLayout->setSpacing(0);
    verticalSplitter_ = new QSplitter(Qt::Vertical, content);
    verticalSplitter_->setHandleWidth(kGap);
    horizontalSplitter_ = new QSplitter(Qt::Horizontal, verticalSplitter_);
    horizontalSplitter_->setHandleWidth(kGap);
    const auto makeCard = [](QWidget* parent) {
        auto* f = new QFrame(parent);
        f->setObjectName("card");
        f->setAttribute(Qt::WA_StyledBackground, true);
        return f;
    };
    const auto cardTitle = [](QWidget* parent) {
        auto* l = new QLabel(parent);
        l->setObjectName("cardTitle");
        return l;
    };

    // Map card.
    canvasContainer_ = makeCard(horizontalSplitter_);
    auto* canvasLayout = new QVBoxLayout(canvasContainer_);
    canvasLayout->setContentsMargins(1, 1, 1, 1);
    canvasLayout->setSpacing(0);
    canvas_ = new Canvas(canvasContainer_);
    canvas_->setMaxZoom(2.0);
    canvas_->setMinZoom(0.25);
    canvas_->setSessionsToDraw(Canvas::SessionDrawingMode::Selected);
    canvas_->setCurrentMouseTool(Canvas::MouseTool::AdjustRoute);
    canvas_->setColorCodingAttribute(WaypointAttribute::Pace);
    canvasLayout->addWidget(canvas_, 1);
    canvas_->installEventFilter(this);

    // Right panel: route style card above a splitter with sessions, split times and the histogram.
    rightPanel_ = new QWidget(horizontalSplitter_);
    auto* rightLayout = new QVBoxLayout(rightPanel_);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(kGap);

    routeStyleCard_ = makeCard(rightPanel_);
    auto* styleLayout = new QVBoxLayout(routeStyleCard_);
    styleLayout->setContentsMargins(10, 4, 8, 8);
    styleLayout->setSpacing(6);
    routeStyleToggle_ = new QToolButton(routeStyleCard_);
    routeStyleToggle_->setObjectName("cardHeader");
    routeStyleToggle_->setIcon(theme::icon("range"));
    routeStyleToggle_->setIconSize(QSize(18, 18));
    routeStyleToggle_->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    routeStyleChevron_ = new QToolButton(routeStyleCard_);
    routeStyleChevron_->setIcon(theme::icon("chevron-up"));
    routeStyleChevron_->setIconSize(QSize(16, 16));
    auto* styleHeader = new QHBoxLayout();
    styleHeader->setSpacing(4);
    styleHeader->addWidget(routeStyleToggle_);
    styleHeader->addStretch(1);
    styleHeader->addWidget(routeStyleChevron_);
    styleLayout->addLayout(styleHeader);
    routeStyleBody_ = new QWidget(routeStyleCard_);
    auto* body = new QVBoxLayout(routeStyleBody_);
    body->setContentsMargins(0, 0, 0, 0);
    body->setSpacing(6);
    // Each row is its own widget so rows can be hidden without leaving gaps. Rows and controls that only
    // apply to the color-coded route line are hidden while the Adjust route tool (monochrome line) is active.
    const auto row = [this, body](std::initializer_list<QWidget*> widgets, bool colorCodingOnly) {
        auto* w = new QWidget(routeStyleBody_);
        auto* l = new QHBoxLayout(w);
        l->setContentsMargins(0, 0, 0, 0);
        l->setSpacing(6);
        for (QWidget* x : widgets) {
            if (x) l->addWidget(x);
            else l->addStretch(1);
        }
        body->addWidget(w);
        if (colorCodingOnly) colorCodingOnlyWidgets_.push_back(w);
        return w;
    };
    for (QLabel* l : {colorCodingAttributesLabel_, routeLineWidthLabel_, smoothingIntervalLengthLabel_, secondaryColorCodingAttributeLabel_})
        l->setFixedWidth(72);
    row({colorCodingAttributesLabel_, colorCodingAttributes_}, true);
    row({colorRangeIntervalSlider_}, true);
    {
        auto* dash = new QLabel(QStringLiteral("–"), routeStyleBody_);
        dash->setObjectName("caption");
        row({colorRangeStartValue_, dash, colorRangeEndValue_, nullptr, actionButton(colorRangeIntervalButton_, false),
             actionButton(toolStripAutoAdjustColorRangeInterval_, true)},
            true);
    }
    monochromeColorButton_ = actionButton(routeLineMaskColorButton_, false);
    row({routeLineWidthLabel_, routeLineWidth_, nullptr, gradientAlphaAdjustmentLabel_, gradientAlphaAdjustment_, monochromeColorButton_}, false);
    colorCodingOnlyWidgets_.push_back(gradientAlphaAdjustmentLabel_);
    colorCodingOnlyWidgets_.push_back(gradientAlphaAdjustment_);
    row({smoothingIntervalLengthLabel_, smoothingIntervalLength_, nullptr, circleTimeRadiusLabel_, circleTimeRadius_}, true);
    row({actionButton(routeLineMaskVisible_, true), nullptr, routeLineMaskWidth_, actionButton(routeLineMaskColorButton_, false)}, true);
    row({secondaryColorCodingAttributeLabel_, secondaryColorCodingAttributes_}, true);
    styleLayout->addWidget(routeStyleBody_);
    rightLayout->addWidget(routeStyleCard_);

    rightSplitter_ = new QSplitter(Qt::Vertical, rightPanel_);
    rightSplitter_->setHandleWidth(kGap);
    rightLayout->addWidget(rightSplitter_, 1);
    sessionPanel_ = makeCard(rightSplitter_);
    auto* sessionLayout = new QVBoxLayout(sessionPanel_);
    sessionLayout->setContentsMargins(10, 6, 6, 6);
    sessionLayout->setSpacing(4);
    sessionsLabel_ = cardTitle(sessionPanel_);
    sessions_ = new QListWidget(sessionPanel_);
    sessions_->setObjectName("sessions");
    sessions_->setFlow(QListView::TopToBottom);
    sessions_->setWrapping(true);  // MultiColumn
    sessionLayout->addWidget(sessionsLabel_);
    sessionLayout->addWidget(sessions_, 1);
    lapGridPanel_ = makeCard(rightSplitter_);
    auto* lapLayout = new QVBoxLayout(lapGridPanel_);
    lapLayout->setContentsMargins(4, 2, 4, 4);
    lapLayout->setSpacing(2);
    lapsLabel_ = cardTitle(lapGridPanel_);
    lapsLabel_->setContentsMargins(6, 0, 0, 0);
    lapColumnsButton_ = new QToolButton(lapGridPanel_);
    lapColumnsButton_->setCheckable(true);
    lapColumnsButton_->setChecked(applicationSettings_->allLapColumnsVisible());
    lapColumnsButton_->setIcon(theme::icon("columns"));
    lapColumnsButton_->setIconSize(QSize(18, 18));
    auto* lapHeader = new QHBoxLayout();
    lapHeader->addWidget(lapsLabel_);
    lapHeader->addStretch(1);
    lapHeader->addWidget(lapColumnsButton_);
    laps_ = new QTreeView(lapGridPanel_);
    laps_->setObjectName("laps");
    lapModel_ = new LapGridModel(this);
    laps_->setModel(lapModel_);
    laps_->setSelectionBehavior(QAbstractItemView::SelectRows);
    laps_->setSelectionMode(QAbstractItemView::SingleSelection);
    laps_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    laps_->setRootIsDecorated(true);
    laps_->setIndentation(16);
    laps_->setExpandsOnDoubleClick(true);
    laps_->setAllColumnsShowFocus(true);
    laps_->header()->setStretchLastSection(false);
    laps_->header()->setSectionsMovable(false);
    laps_->header()->setSectionsClickable(true);
    laps_->header()->setHighlightSections(false);
    laps_->header()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    laps_->setFrameShape(QFrame::NoFrame);
    laps_->setContextMenuPolicy(Qt::CustomContextMenu);
    laps_->setWordWrap(false);
    laps_->setAlternatingRowColors(true);
    laps_->setItemDelegate(new LapDetailDelegate(laps_));
    laps_->installEventFilter(this);
    lapLayout->addLayout(lapHeader);
    lapLayout->addWidget(laps_, 1);
    lapHistogramContainerPanel_ = makeCard(rightSplitter_);
    auto* histLayout = new QVBoxLayout(lapHistogramContainerPanel_);
    histLayout->setContentsMargins(10, 2, 4, 4);
    histLayout->setSpacing(2);
    lapHistogramPanel_ = new LapHistogramPanel(this);
    lapHistogramToolstrip_ = new QToolBar(lapHistogramContainerPanel_);
    lapHistogramToolstrip_->setIconSize(QSize(18, 18));
    exportLapHistogramImage_ = makeAction("exportLapHistogramImage");
    exportLapHistogramImage_->setVisible(false);
    lapHistogramBinWidthLabel_ = caption();
    lapHistogramToolstrip_->addWidget(lapHistogramBinWidthLabel_);
    lapHistogramBinWidth_ = new QLineEdit(this);
    lapHistogramBinWidth_->setFixedWidth(64);
    lapHistogramBinWidth_->installEventFilter(this);
    lapHistogramToolstrip_->addWidget(lapHistogramBinWidth_);
    lapHistogramToolstripSeparator1_ = lapHistogramToolstrip_->addSeparator();
    lapHistogramToolstripSeparator1_->setVisible(false);
    lapHistogramToolstrip_->addAction(exportLapHistogramImage_);
    distributionLabel_ = cardTitle(lapHistogramContainerPanel_);
    auto* histHeader = new QHBoxLayout();
    histHeader->addWidget(distributionLabel_);
    histHeader->addStretch(1);
    histHeader->addWidget(lapHistogramToolstrip_);
    histLayout->addLayout(histHeader);
    histLayout->addWidget(lapHistogramPanel_, 1);
    rightSplitter_->setStretchFactor(0, 0);
    rightSplitter_->setStretchFactor(1, 1);
    rightSplitter_->setStretchFactor(2, 0);
    rightSplitter_->setSizes({80, 300, 170});
    for (int i = 0; i < 3; i++) rightSplitter_->setCollapsible(i, false);

    // Line graph card.
    bottomPanel_ = makeCard(verticalSplitter_);
    auto* bottomLayout = new QVBoxLayout(bottomPanel_);
    bottomLayout->setContentsMargins(4, 4, 4, 4);
    lineGraph_ = new LineGraphControl(bottomPanel_);
    {
        auto graph = std::make_shared<LineGraph>();
        QFont f = font();
        f.setPointSizeF(8.0);
        graph->setFont(f);
        graph->setFontColor(theme::kMuted);
        graph->setBorderPen(QPen(theme::kBorder, 1.0));
        graph->setGridPen(QPen(theme::kSubtle, 1.0));
        graph->setLinePen(QPen(theme::kInk, 1.5));
        graph->setLapPen(QPen(QColor(0xC8, 0x00, 0x7F, 140), 1.0, Qt::DashLine));
        lineGraph_->setGraph(graph);
    }
    bottomLayout->addWidget(lineGraph_);

    horizontalSplitter_->addWidget(canvasContainer_);
    horizontalSplitter_->addWidget(rightPanel_);
    horizontalSplitter_->setStretchFactor(0, 1);
    horizontalSplitter_->setStretchFactor(1, 0);
    horizontalSplitter_->setSizes({786, 320});
    verticalSplitter_->addWidget(horizontalSplitter_);
    verticalSplitter_->addWidget(bottomPanel_);
    verticalSplitter_->setStretchFactor(0, 1);
    verticalSplitter_->setStretchFactor(1, 0);
    verticalSplitter_->setSizes({480, kDefaultGraphHeight});
    verticalSplitter_->setCollapsible(0, false);
    verticalSplitter_->setCollapsible(1, false);
    horizontalSplitter_->setCollapsible(0, false);
    horizontalSplitter_->setCollapsible(1, false);
    contentLayout->addWidget(verticalSplitter_, 1);

    // Empty state, shown when no document is open.
    emptyState_ = new QWidget(content);
    emptyState_->setObjectName("emptyState");
    auto* emptyLayout = new QVBoxLayout(emptyState_);
    emptyLayout->setSpacing(14);
    emptyLayout->addStretch(1);
    auto* emptyLogo = new QLabel(emptyState_);
    emptyLogo->setPixmap(QIcon(":/logo/mark.svg").pixmap(QSize(96, 96), qApp->devicePixelRatio()));
    emptyLogo->setAlignment(Qt::AlignCenter);
    auto* emptyWordmark = new QLabel(QStringLiteral("FastRoute"), emptyState_);
    emptyWordmark->setObjectName("wordmark");
    emptyWordmark->setStyleSheet(QStringLiteral("font-size: 22pt;"));
    emptyWordmark->setAlignment(Qt::AlignCenter);
    emptyNewButton_ = new QPushButton(emptyState_);
    emptyNewButton_->setDefault(true);
    emptyOpenButton_ = new QPushButton(theme::icon("open"), QString(), emptyState_);
    emptyAddEventButton_ = new QPushButton(theme::icon("event"), QString(), emptyState_);
    auto* emptyButtons = new QHBoxLayout();
    emptyButtons->addStretch(1);
    emptyButtons->addWidget(emptyNewButton_);
    emptyButtons->addWidget(emptyOpenButton_);
    emptyButtons->addWidget(emptyAddEventButton_);
    emptyButtons->addStretch(1);
    emptyLayout->addWidget(emptyLogo);
    emptyLayout->addWidget(emptyWordmark);
    emptyLayout->addSpacing(6);
    emptyLayout->addLayout(emptyButtons);
    emptyLayout->addStretch(2);
    contentLayout->addWidget(emptyState_, 1);

    momentaneousInfoPanel_ = new MomentaneousInfoPanel(this);
    centralLayout->addWidget(content, 1);
    centralLayout->addWidget(momentaneousInfoPanel_);
    setCentralWidget(central);

    retranslateUi();

    // ---- Connections
    connect(menuFileNew_, &QAction::triggered, this, [this] { newDocument(); });
    connect(toolStripNew_, &QAction::triggered, this, [this] { newDocument(); });
    connect(menuFileAddEvent_, &QAction::triggered, this, [this] { addEvent(); });
    connect(manipulateMap_, &QAction::triggered, this, &MainWindow::manipulateMap);
    connect(editEvent_, &QAction::triggered, this, &MainWindow::editEvent);
    connect(uploadEvent_, &QAction::triggered, this, &MainWindow::uploadEvent);
    startInstance = [](const QStringList& args) { return QProcess::startDetached(QCoreApplication::applicationFilePath(), args); };
    connect(menuSettingsDatabase_, &QAction::triggered, this, [this] { DatabaseSettingsForm(applicationSettings_, this).exec(); });
    connect(menuFileOpen_, &QAction::triggered, this, &MainWindow::openDocumentShowDialog);
    connect(toolStripOpen_, &QAction::triggered, this, &MainWindow::openDocumentShowDialog);
    connect(menuFileSave_, &QAction::triggered, this, &MainWindow::saveDocument);
    connect(toolStripSave_, &QAction::triggered, this, &MainWindow::saveDocument);
    connect(menuFileSaveAs_, &QAction::triggered, this, &MainWindow::saveDocumentShowDialog);
    connect(menuFileExportImage_, &QAction::triggered, this, &MainWindow::exportImage);
    connect(menuFileExportGPX_, &QAction::triggered, this, &MainWindow::exportGpx);
    connect(menuFileExportKMZ_, &QAction::triggered, this, &MainWindow::exportKmz);
    connect(menuFileExportRouteData_, &QAction::triggered, this, &MainWindow::exportRouteData);
    connect(menuFileExit_, &QAction::triggered, this, &QWidget::close);
    connect(menuFileImportSessions_, &QAction::triggered, this, [this] {
        AddSessionsForm form(canvas_->document(), applicationSettings_, this);
        if (form.exec() == QDialog::Accepted) {
            canvas_->document()->setSessions(form.sessions());
            SessionCollection selected;
            for (const auto& s : *canvas_->document()->sessions()) selected.add(s);
            canvas_->setSelectedSessions(selected);
            updateUI();
            updatingUINowCounter_++;
            populateSessionList();
            updatingUINowCounter_--;
            canvas_->drawMap(Canvas::Route | Canvas::Markers);
        }
    });
    connect(menuEditUndo_, &QAction::triggered, this, &MainWindow::undo);
    connect(toolStripUndo_, &QAction::triggered, this, &MainWindow::undo);
    connect(menuEditRedo_, &QAction::triggered, this, &MainWindow::redo);
    connect(toolStripRedo_, &QAction::triggered, this, &MainWindow::redo);
    connect(menuEditChangeStartTime_, &QAction::triggered, this, &MainWindow::changeStartTime);
    connect(menuViewRightPanelVisible_, &QAction::toggled, this, [this](bool c) { if (!updatingUINow()) toggleRightPanel(c); });
    connect(toolStripRightPanelVisible_, &QAction::toggled, this, [this](bool c) { if (!updatingUINow()) toggleRightPanel(c); });
    connect(menuViewBottomPanelVisible_, &QAction::toggled, this, [this](bool c) { if (!updatingUINow()) toggleBottomPanel(c); });
    connect(toolStripBottomPanelVisible_, &QAction::toggled, this, [this](bool c) { if (!updatingUINow()) toggleBottomPanel(c); });
    connect(menuToolsOpenInGoogleEarth_, &QAction::triggered, this,
            [this] { if (canvas_->document()) openInGoogleEarth(canvas_->document(), std::nullopt, std::nullopt, nullptr); });
    connect(toolStripOpenInGoogleEarth_, &QAction::triggered, this,
            [this] { if (canvas_->document()) openInGoogleEarth(canvas_->document(), std::nullopt, std::nullopt, nullptr); });
    connect(menuToolsOpenMultipleFilesInGoogleEarth_, &QAction::triggered, this, &MainWindow::openMultipleFilesInGoogleEarth);
    connect(menuSettingsLanguage_, &QAction::triggered, this, &MainWindow::selectUICulture);
    connect(menuHelpHelp_, &QAction::triggered, this, &MainWindow::showHelp);
    connect(menuHelpWhatsNew_, &QAction::triggered, this, [] { QDesktopServices::openUrl(QUrl(QLatin1String(update::kRepositoryUrl) + QStringLiteral("/releases"))); });
    connect(menuHelpReportProblem_, &QAction::triggered, this, [] { QDesktopServices::openUrl(QUrl(QLatin1String(update::kRepositoryUrl) + QStringLiteral("/issues"))); });
    connect(menuHelpAbout_, &QAction::triggered, this, [this] {
        AboutBox box(this);
        box.exec();
    });
    connect(menuHelpCheckForUpdates_, &QAction::triggered, this, [this] { updateChecker_->checkNow(); });
    connect(toolStripToolPointer_, &QAction::triggered, this, [this] { setMouseTool(Canvas::MouseTool::Pointer); });
    connect(toolStripToolAdjustRoute_, &QAction::triggered, this, [this] { setMouseTool(Canvas::MouseTool::AdjustRoute); });
    connect(toolStripToolZoomIn_, &QAction::triggered, this, [this] { setMouseTool(Canvas::MouseTool::ZoomIn); });
    connect(toolStripToolZoomOut_, &QAction::triggered, this, [this] { setMouseTool(Canvas::MouseTool::ZoomOut); });
    connect(toolStripToolCut_, &QAction::triggered, this, [this] { setMouseTool(Canvas::MouseTool::Cut); });
    connect(toolStripToolLap_, &QAction::triggered, this, [this] { setMouseTool(Canvas::MouseTool::Lap); });
    connect(toolStripZoom_, &QComboBox::activated, this, [this](int) { updateZoom(); });
    connect(zoomInButton_, &QToolButton::clicked, this, [this] { canvas_->setZoom(canvas_->zoom() * 4.0 / 3.0); });
    connect(zoomOutButton_, &QToolButton::clicked, this, [this] { canvas_->setZoom(canvas_->zoom() * 0.75); });
    connect(zoomFitButton_, &QToolButton::clicked, this, [this] { canvas_->zoomToFit(); });
    connect(lapColumnsButton_, &QToolButton::toggled, this, [this](bool checked) {
        if (updatingUINow()) return;
        applicationSettings_->setAllLapColumnsVisible(checked);
        calculateLapInfo();
    });
    connect(routeStyleToggle_, &QToolButton::clicked, this, [this] { setRouteStyleExpanded(routeStyleBody_->isHidden()); });
    connect(routeStyleChevron_, &QToolButton::clicked, this, [this] { setRouteStyleExpanded(routeStyleBody_->isHidden()); });
    connect(emptyNewButton_, &QPushButton::clicked, toolStripNew_, &QAction::trigger);
    connect(emptyOpenButton_, &QPushButton::clicked, toolStripOpen_, &QAction::trigger);
    connect(emptyAddEventButton_, &QPushButton::clicked, menuFileAddEvent_, &QAction::trigger);
    connect(toolStripZoom_->lineEdit(), &QLineEdit::returnPressed, this, [this] {
        updateZoom();
        toolStripZoom_->lineEdit()->selectAll();
    });

    connect(canvas_, &Canvas::documentChanged, this, &MainWindow::canvasDocumentChanged);
    connect(canvas_, &Canvas::beforeZoomChanged, this, &MainWindow::canvasBeforeZoomChanged);
    connect(canvas_, &Canvas::afterZoomChanged, this, &MainWindow::canvasAfterZoomChanged);
    connect(canvas_, &Canvas::routeMouseHover, this, &MainWindow::canvasRouteMouseHover);
    connect(canvas_, &Canvas::currentSessionChanged, this, &MainWindow::canvasCurrentSessionChanged);
    connect(canvas_, &Canvas::actionPerformed, this, &MainWindow::handleAction);
    connect(canvas_, &Canvas::mouseLeave, this, &MainWindow::resetMomentaneousInfo);

    connect(laps_->selectionModel(), &QItemSelectionModel::selectionChanged, this, [this] { lapsSelectionChanged(); });
    connect(laps_, &QWidget::customContextMenuRequested, this, &MainWindow::lapsContextMenu);
    connect(laps_->header(), &QHeaderView::sectionClicked, this, &MainWindow::lapsHeaderClicked);
    connect(sessions_, &QListWidget::currentRowChanged, this, &MainWindow::sessionsCurrentRowChanged);
    connect(sessions_, &QListWidget::itemChanged, this, &MainWindow::sessionsItemChanged);
    connect(lineGraph_, &LineGraphControl::graphMouseHover, this, &MainWindow::lineGraphMouseHover);
    connect(lineGraph_, &LineGraphControl::graphMouseDown, this, &MainWindow::lineGraphMouseDown);
    lineGraph_->installEventFilter(this);
    connect(momentaneousInfoPanel_, &QWidget::customContextMenuRequested, this, &MainWindow::momentaneousInfoContextMenu);
    connect(exportLapHistogramImage_, &QAction::triggered, this, &MainWindow::exportLapHistogramImage);

    connect(colorCodingAttributes_, &QComboBox::currentIndexChanged, this, [this](int) { colorCodingAttributesChanged(); });
    connect(secondaryColorCodingAttributes_, &QComboBox::currentIndexChanged, this, [this](int) { colorCodingAttributesChanged(); });
    connect(colorRangeIntervalSlider_, &ColorRangeIntervalSlider::colorRangeStartValueChanged, this,
            &MainWindow::colorRangeIntervalSliderStartValueChanged);
    connect(colorRangeIntervalSlider_, &ColorRangeIntervalSlider::colorRangeEndValueChanged, this,
            &MainWindow::colorRangeIntervalSliderEndValueChanged);
    connect(colorRangeIntervalSlider_, &ColorRangeIntervalSlider::colorRangeStartValueChanging, this,
            &MainWindow::colorRangeIntervalSliderStartValueChanging);
    connect(colorRangeIntervalSlider_, &ColorRangeIntervalSlider::colorRangeEndValueChanging, this,
            &MainWindow::colorRangeIntervalSliderEndValueChanging);
    connect(colorRangeIntervalSlider_, &ColorRangeIntervalSlider::colorRangeClicked, this, [this](QMouseEvent*) { showGradientEditor(); });
    connect(colorRangeIntervalButton_, &QAction::triggered, this, &MainWindow::colorRangeIntervalButtonClick);
    connect(toolStripAutoAdjustColorRangeInterval_, &QAction::toggled, this, [this](bool checked) {
        if (!updatingUINow()) {
            applicationSettings_->setAutoAdjustColorRangeInterval(checked);
            if (checked) performColorRangeIntervalAutoAdjustment();
        }
    });
    connect(gradientAlphaAdjustment_, &QSlider::valueChanged, this, [this](int) { gradientAlphaAdjustmentValueChanged(); });
    connect(gradientAlphaAdjustment_, &QSlider::sliderReleased, this, &MainWindow::gradientAlphaAdjustmentReleased);
    connect(routeLineMaskVisible_, &QAction::toggled, this, [this](bool) { routeLineMaskVisibleChanged(); });
    connect(routeLineMaskColorButton_, &QAction::triggered, this, &MainWindow::routeLineMaskColorButtonClick);
    connect(routeLineWidth_, &QDoubleSpinBox::valueChanged, this, [this](double) { routeLineWidthChanged(); });
    connect(routeLineMaskWidth_, &QDoubleSpinBox::valueChanged, this, [this](double) { routeLineMaskWidthChanged(); });
    connect(colorRangeStartValue_, &QLineEdit::returnPressed, this, [this] {
        colorRangeStartValueLeave();
        colorRangeStartValue_->selectAll();
    });
    connect(colorRangeEndValue_, &QLineEdit::returnPressed, this, [this] {
        colorRangeEndValueLeave();
        colorRangeEndValue_->selectAll();
    });
    connect(smoothingIntervalLength_, &QLineEdit::returnPressed, this, [this] {
        validateAndFormatSmoothingIntervalLengthValue();
        smoothingIntervalLength_->selectAll();
    });
    connect(circleTimeRadius_, &QLineEdit::returnPressed, this, [this] {
        validateAndFormatCircleTimeRadiusValue();
        circleTimeRadius_->selectAll();
    });
    connect(lapHistogramBinWidth_, &QLineEdit::returnPressed, this, [this] {
        validateAndFormatLapHistogramBinWidthValue();
        lapHistogramBinWidth_->selectAll();
    });
}

void MainWindow::retranslateUi() {
    menuFile_->setTitle(tr("&File"));
    menuFileNew_->setText(tr("&New..."));
    menuFileAddEvent_->setText(tr("Add event..."));
    menuFileOpen_->setText(tr("&Open..."));
    menuFileSave_->setText(tr("&Save"));
    menuFileSaveAs_->setText(tr("Save &as..."));
    menuFileExport_->setTitle(tr("&Export"));
    menuFileExportImage_->setText(tr("&Image..."));
    menuFileExportGPX_->setText(tr("&GPX..."));
    menuFileExportKMZ_->setText(tr("&KMZ..."));
    menuFileExportRouteData_->setText(tr("&Route data..."));
    menuFileImportSessions_->setText(tr("I&mport routes..."));
    menuFileExit_->setText(tr("E&xit"));
    menuEdit_->setTitle(tr("&Edit"));
    menuEditUndo_->setText(tr("&Undo"));
    menuEditRedo_->setText(tr("&Redo"));
    menuEditChangeStartTime_->setText(tr("Change &start time..."));
    menuView_->setTitle(tr("&View"));
    menuViewRightPanelVisible_->setText(tr("Show &right panel"));
    menuViewBottomPanelVisible_->setText(tr("Show &bottom panel"));
    menuTools_->setTitle(tr("&Tools"));
    menuToolsOpenInGoogleEarth_->setText(tr("Open in Google &Earth..."));
    menuToolsOpenMultipleFilesInGoogleEarth_->setText(tr("Open &multiple QuickRoute files in Google Earth..."));
    menuSettings_->setTitle(tr("&Settings"));
    menuSettingsLanguage_->setText(tr("&Language..."));
    menuSettingsDatabase_->setText(tr("Event database..."));
    menuHelp_->setTitle(tr("&Help"));
    menuHelpHelp_->setText(tr("User guide"));
    menuHelpWhatsNew_->setText(tr("What's new"));
    menuHelpReportProblem_->setText(tr("Report a problem"));
    helpButton_->setToolTip(tr("Help"));
    menuHelpAbout_->setText(tr("&About..."));
    menuHelpCheckForUpdates_->setText(tr("Check for updates..."));

    toolStripNew_->setToolTip(tr("New (Ctrl+N)"));
    toolStripOpen_->setToolTip(tr("Open (Ctrl+O)"));
    manipulateMap_->setText(tr("Rotate, crop or resize the map"));
    editEvent_->setText(tr("Edit event"));
    uploadEvent_->setText(tr("Upload to the website"));
    toolStripSave_->setToolTip(tr("Save (Ctrl+S)"));
    toolStripUndo_->setToolTip(tr("Undo (Ctrl+Z)"));
    toolStripRedo_->setToolTip(tr("Redo (Ctrl+Y)"));
    toolStripZoom_->setToolTip(tr("Zoom"));
    toolStripToolPointer_->setToolTip(tr("Pointer"));
    toolStripToolAdjustRoute_->setToolTip(tr("Adjust route"));
    toolStripToolLap_->setToolTip(tr("Add split time"));
    toolStripToolCut_->setToolTip(tr("Crop route"));
    toolStripToolZoomIn_->setToolTip(tr("Zoom in"));
    toolStripToolZoomOut_->setToolTip(tr("Zoom out"));
    toolStripOpenInGoogleEarth_->setToolTip(tr("Open in Google Earth (Ctrl+E)"));
    toolStripRightPanelVisible_->setToolTip(tr("Show right panel (Ctrl+Shift+R)"));
    toolStripBottomPanelVisible_->setToolTip(tr("Show bottom panel (Ctrl+Shift+B)"));
    colorCodingAttributes_->setToolTip(tr("Color code the route by..."));
    colorRangeStartValue_->setToolTip(tr("Starting value of color range"));
    colorRangeIntervalSlider_->setToolTip(tr("Route line color coding"));
    colorRangeEndValue_->setToolTip(tr("Ending value of color range"));
    colorRangeIntervalButton_->setToolTip(tr("Set the color range interval"));
    toolStripAutoAdjustColorRangeInterval_->setToolTip(tr("Auto adjust the color range interval"));
    gradientAlphaAdjustment_->setToolTip(tr("Route line transparency"));
    routeLineWidthLabel_->setToolTip(tr("Route line width"));
    routeLineWidth_->setToolTip(tr("Route line width"));
    routeLineMaskVisible_->setToolTip(tr("Show route line edges"));
    routeLineMaskWidth_->setToolTip(tr("Route line edge width"));
    routeLineMaskColorButton_->setToolTip(tr("Route line edge color"));
    secondaryColorCodingAttributeLabel_->setToolTip(tr("Secondary route color coding"));
    secondaryColorCodingAttributes_->setToolTip(tr("Secondary route color coding"));
    smoothingIntervalLengthLabel_->setToolTip(tr("Smoothing interval length"));
    smoothingIntervalLength_->setToolTip(tr("Smoothing interval length"));
    circleTimeRadiusLabel_->setToolTip(tr("Circle radius for approaching and leaving times"));
    circleTimeRadius_->setToolTip(tr("Circle radius for approaching and leaving times"));
    lapsLabel_->setText(tr("Split times"));
    exportButton_->setToolTip(QString(tr("&Export")).remove('&'));
    zoomInButton_->setToolTip(tr("Zoom in"));
    zoomOutButton_->setToolTip(tr("Zoom out"));
    zoomFitButton_->setToolTip(tr("Fit map to window"));
    lapColumnsButton_->setToolTip(tr("Show all columns"));
    settingsButton_->setToolTip(QString(tr("&Settings")).remove('&'));
    routeStyleToggle_->setText(tr("Route line style"));
    routeStyleChevron_->setToolTip(tr("Route line style"));
    colorCodingAttributesLabel_->setText(tr("Color by"));
    colorCodingAttributesLabel_->setToolTip(tr("Color code the route by..."));
    routeLineWidthLabel_->setText(tr("Line width"));
    gradientAlphaAdjustmentLabel_->setText(tr("Opacity"));
    gradientAlphaAdjustmentLabel_->setToolTip(tr("Route line transparency"));
    smoothingIntervalLengthLabel_->setText(tr("Smoothing"));
    circleTimeRadiusLabel_->setText(tr("Circle time"));
    secondaryColorCodingAttributeLabel_->setText(tr("2nd color"));
    toolStripAutoAdjustColorRangeInterval_->setText(tr("Auto"));
    routeLineMaskVisible_->setText(tr("Edges"));
    sessionsLabel_->setText(tr("Routes"));
    distributionLabel_->setText(tr("Distribution"));
    lapHistogramBinWidthLabel_->setText(tr("Bar width"));
    emptyNewButton_->setText(QString(tr("&New...")).remove('&').remove(QStringLiteral("...")));
    emptyOpenButton_->setText(QString(tr("&Open...")).remove('&').remove(QStringLiteral("...")));
    emptyAddEventButton_->setText(QString(tr("Add event...")).remove(QStringLiteral("...")));
    exportLapHistogramImage_->setToolTip(tr("Export histogram"));
    lapHistogramBinWidth_->setToolTip(tr("Bar width"));
    setWindowTitle(QStringLiteral("FastRoute"));
}

// -----------------------------------------------------------------------------------------------
// Helpers

WaypointAttribute MainWindow::selectedColorCodingAttribute() const {
    const QVariant v = colorCodingAttributes_->currentData();
    return v.isValid() ? static_cast<WaypointAttribute>(v.toInt()) : WaypointAttribute::Pace;
}

void MainWindow::setSelectedColorCodingAttribute(WaypointAttribute v) {
    const int idx = colorCodingAttributes_->findData(static_cast<int>(v));
    if (idx >= 0 && idx != colorCodingAttributes_->currentIndex()) colorCodingAttributes_->setCurrentIndex(idx);
}

std::optional<WaypointAttribute> MainWindow::selectedSecondaryColorCodingAttribute() const {
    const QVariant v = secondaryColorCodingAttributes_->currentData();
    if (!v.isValid() || v.toInt() < 0) return std::nullopt;
    return static_cast<WaypointAttribute>(v.toInt());
}

void MainWindow::setSelectedSecondaryColorCodingAttribute(std::optional<WaypointAttribute> v) {
    const int idx = secondaryColorCodingAttributes_->findData(v ? static_cast<int>(*v) : -1);
    if (idx >= 0 && idx != secondaryColorCodingAttributes_->currentIndex()) secondaryColorCodingAttributes_->setCurrentIndex(idx);
}

RouteLineSettingsPtr MainWindow::currentRouteLineSettings() const {
    if (!canvas_->currentSession()) return nullptr;
    return canvas_->currentSession()->settings()->routeLineSettingsCollection().at(selectedColorCodingAttribute());
}

numeric::ScaleCreatorBasePtr MainWindow::createScaleCreatorLikeSlider(double min, double max, int maxNoOfMarkers) const {
    // Activator.CreateInstance(colorRangeIntervalSlider.SliderControl.ScaleCreator.GetType(), min, max, n, false)
    const auto& sc = colorRangeIntervalSlider_->scaleCreator();
    if (std::dynamic_pointer_cast<numeric::TimeScaleCreator>(sc)) return std::make_shared<numeric::TimeScaleCreator>(min, max, maxNoOfMarkers, false);
    if (std::dynamic_pointer_cast<numeric::IntScaleCreator>(sc)) return std::make_shared<numeric::IntScaleCreator>(min, max, maxNoOfMarkers, false);
    return std::make_shared<numeric::DoubleScaleCreator>(min, max, maxNoOfMarkers, false);
}

QString MainWindow::fileNameProposalBase() const {
    const DocumentPtr& doc = canvas_->document();
    const QString name = (doc && !doc->fileName().isNull()) ? doc->fileName() : untitledDocumentFileNameProposal_;
    return QFileInfo(name).completeBaseName();
}

QString MainWindow::initialFolder(int type) const {
    const auto& m = applicationSettings_->initialFolders();
    const auto it = m.find(static_cast<ApplicationSettings::FileDialogType>(type));
    return it == m.end() ? QString() : it->second;
}

void MainWindow::setInitialFolder(int type, const QString& fileName) {
    applicationSettings_->initialFolders()[static_cast<ApplicationSettings::FileDialogType>(type)] = QFileInfo(fileName).absolutePath();
}

QString MainWindow::showFileDialog(bool save, const QString& title, const QString& netFilter, const QString& directory,
                                   const QString& fileName, int* filterIndex) {
    const QString qtFilter = io::netFilterToQtFilter(netFilter);
    const QStringList filters = qtFilter.split(";;");
    QFileDialog dlg(this, title, directory);
    dlg.setNameFilters(filters);
    dlg.setAcceptMode(save ? QFileDialog::AcceptSave : QFileDialog::AcceptOpen);
    dlg.setFileMode(save ? QFileDialog::AnyFile : QFileDialog::ExistingFile);
    if (!fileName.isEmpty()) dlg.selectFile(fileName);
    if (filterIndex && *filterIndex >= 1 && *filterIndex <= filters.size()) dlg.selectNameFilter(filters[*filterIndex - 1]);
    if (save) {
        // AddExtension: use the first extension of the selected filter.
        const auto updateSuffix = [&dlg](const QString& filter) {
            const QRegularExpressionMatch m = QRegularExpression(R"(\*\.(\w+))").match(filter);
            dlg.setDefaultSuffix(m.hasMatch() ? m.captured(1) : QString());
        };
        updateSuffix(dlg.selectedNameFilter());
        connect(&dlg, &QFileDialog::filterSelected, &dlg, updateSuffix);
    }
    if (dlg.exec() != QDialog::Accepted || dlg.selectedFiles().isEmpty()) return QString();
    if (filterIndex) *filterIndex = static_cast<int>(filters.indexOf(dlg.selectedNameFilter())) + 1;
    return dlg.selectedFiles().first();
}

void MainWindow::showExceptionMessageBox(const std::exception& e, const QString& title) {
    ExceptionMessageBox box(title, e, this);
    box.exec();
}

void MainWindow::showExceptionMessageBox(const QString& message, const std::exception& e, const QString& title) {
    ExceptionMessageBox box(title, message, QString::fromUtf8(e.what()), this);
    box.exec();
}

void MainWindow::beginWork() {
    workLevel_++;
    if (workLevel_ == 1) QApplication::setOverrideCursor(Qt::WaitCursor);
}

void MainWindow::endWork() {
    workLevel_--;
    if (workLevel_ == 0) QApplication::restoreOverrideCursor();
    if (workLevel_ < 0) workLevel_ = 0;
}

// -----------------------------------------------------------------------------------------------
// Documents

void MainWindow::newDocument(const QString& routeFileName) {
    if (documentChanged_ && querySaveDocument() == QMessageBox::Cancel) return;
    CreateNewForm form(routeFileName, applicationSettings_, this);
    initPersons(form);
    if (form.exec() == QDialog::Accepted) showNewDocument(form);
}

void MainWindow::addEvent(const std::vector<QString>& files) {
    if (documentChanged_ && querySaveDocument() == QMessageBox::Cancel) return;
    AddEventForm eventForm(applicationSettings_, this);
    // Once the window is open: reading a file may ask which activity to use.
    if (!files.empty()) QTimer::singleShot(0, &eventForm, [&eventForm, files] { eventForm.addFiles(files); });
    if (eventForm.exec() != QDialog::Accepted) return;
    const database::CreatedEvent& event = eventForm.createdEvent();
    // The open document may be in the folder that was renamed.
    if (const DocumentPtr& doc = canvas_->document(); doc && !event.renamedFrom.isEmpty()) {
        const QString path = QDir::fromNativeSeparators(doc->fileName());
        if (path.startsWith(event.renamedFrom + '/', Qt::CaseInsensitive)) doc->setFileName(event.renamedTo + path.mid(event.renamedFrom.size()));
    }
    updateRecentDocumentsListInMenu();
    CreateNewForm form(QString(), applicationSettings_, this);
    initPersons(form);
    form.setMapImageFileName(event.mapFile);
    form.setRouteFileName(event.routeFile);
    form.setImportedRoute(eventForm.importedRoute());
    if (!form.importFiles()) return;
    showNewDocument(form);
    databaseDocumentFileName_ = event.documentFile;
    updateUI();
    // The other maps of a map exchange.
    const std::vector<database::EventMap> maps = database::readEvent(event.folder).maps;
    for (size_t i = 1; i < maps.size(); i++) startForMap(QDir(event.folder).filePath(maps[i].document));
}

QString MainWindow::eventFolder() const {
    const DocumentPtr& doc = canvas_->document();
    if (!doc) return QString();
    const QString fileName = doc->fileName().isNull() ? databaseDocumentFileName_ : doc->fileName();
    const QString folder = fileName.isEmpty() ? QString() : QFileInfo(fileName).absolutePath();
    return database::isEventFolder(folder) ? folder : QString();
}

bool MainWindow::editEvent() {
    if (!canvas_->document()) return false;
    AddEventForm form(applicationSettings_, this);
    form.setOpenDocument([this] { return eventDocument(); }, [this](const QString& fileName) { startForMap(fileName); });
    form.setChangeFiles([this](const QString& fileName) { return changeMapFile(fileName); },
                        [this](const QString& fileName, const importers::ImportResultPtr& result) { return changeRouteFile(fileName, result); });
    const QString documentName = canvas_->document()->fileName();
    if (const QString folder = eventFolder(); !folder.isEmpty()) {
        if (!form.editEvent(folder)) return false;
        // The open document may not be one of the event's maps.
        if (!database::isEventDocument(folder, eventDocument())) form.showFiles(mapSourceName_, routeSourceName_);
    } else {
        form.describeEvent(documentEventInfo(), mapSourceName_.isEmpty() ? documentName : mapSourceName_, [this] {
            // event.json belongs next to the document, so that has to be saved first.
            if (canvas_->document()->fileName().isNull()) saveDocument();
            const QString fileName = canvas_->document()->fileName();
            return fileName.isEmpty() ? QString() : QFileInfo(fileName).absolutePath();
        });
        if (!documentName.isEmpty()) form.showFolder(QFileInfo(documentName).absolutePath());
    }
    const bool accepted = form.exec() == QDialog::Accepted;
    updateUI();
    if (accepted)
        for (const QString& document : form.addedMaps()) startForMap(QDir(eventFolder()).filePath(document));
    return accepted;
}

database::EventInfo MainWindow::documentEventInfo() const {
    database::EventInfo info;
    info.mapFile = mapSourceName_;
    info.routeFile = routeSourceName_;
    const DocumentPtr& doc = canvas_->document();
    if (!doc || !doc->sessions() || doc->sessions()->count() == 0) return info;
    const RoutePtr& route = (*doc->sessions())[0]->route();
    if (const WaypointPtr first = route ? route->firstWaypoint() : nullptr) {
        info.startTime = first->time().toLocalTime().toQDateTime();
        info.date = info.startTime.date();
        info.startPosition = first->longLat();
    }
    return info;
}

bool MainWindow::changeMapFile(const QString& fileName) {
    const DocumentPtr doc = canvas_->document();
    CreateNewForm form(QString(), applicationSettings_, QApplication::activeModalWidget());
    form.setMapImageFileName(fileName);
    if (!form.readMap()) return false;
    const bool adjusted = std::any_of(doc->sessions()->begin(), doc->sessions()->end(), [](const SessionPtr& s) { return !s->handleCollection().empty(); });
    if (adjusted && !doc->fitsAdjustment(*form.map()) && !confirmNewAdjustment()) return false;
    try {
        if (const QString folder = eventFolder(); !folder.isEmpty() && database::isEventDocument(folder, eventDocument()))
            database::replaceMapFile(folder, eventDocument(), fileName);
    } catch (const fr::Exception& e) {
        QMessageBox::critical(QApplication::activeModalWidget(), editEvent_->text(), e.message());
        return false;
    }
    mapSourceName_ = QFileInfo(fileName).fileName();
    mapSourceFolder_ = QFileInfo(fileName).absolutePath();
    doc->replaceMap(form.map(), form.initialTransformation());
    showChangedDocument();
    return true;
}

bool MainWindow::changeRouteFile(const QString& fileName, const importers::ImportResultPtr& result) {
    const DocumentPtr doc = canvas_->document();
    const SessionPtr session = canvas_->currentSession();
    if (!session) return false;
    const RoutePtr route = result->route();
    const WaypointPtr first = route->firstWaypoint();
    if (!session->handleCollection().empty() && !confirmNewAdjustment()) return false;
    try {
        if (const QString folder = eventFolder(); !folder.isEmpty() && database::isEventDocument(folder, eventDocument()))
            database::replaceRouteFile(folder, fileName, first->time().toLocalTime().toQDateTime(), first->longLat());
    } catch (const fr::Exception& e) {
        QMessageBox::critical(QApplication::activeModalWidget(), editEvent_->text(), e.message());
        return false;
    }
    routeSourceName_ = QFileInfo(fileName).fileName();
    const SessionPtr replaced = doc->replaceRoute(session, route, result->laps());
    canvas_->setCurrentSession(replaced);
    SessionCollection selected;
    selected.add(replaced);
    canvas_->setSelectedSessions(selected);
    initColorRangeIntervals();
    showChangedDocument();
    return true;
}

void MainWindow::manipulateMap() {
    const DocumentPtr doc = canvas_->document();
    if (!doc) return;
    ImageManipulator form(doc->map()->image(), this);
    form.setWindowTitle(manipulateMap_->text());
    if (form.exec() != QDialog::Accepted || !form.isManipulated()) return;
    const auto action = std::make_shared<actions::TransformMapAction>(doc, std::make_shared<Map>(form.manipulatedImage()), form.transformation());
    action->execute();
    handleAction(action);
}

bool MainWindow::confirmNewAdjustment() {
    return QMessageBox::question(QApplication::activeModalWidget(), editEvent_->text(), tr("The route has to be adjusted to the map again. Continue?"), QMessageBox::Yes | QMessageBox::No,
                                 QMessageBox::No) == QMessageBox::Yes;
}

void MainWindow::showChangedDocument() {
    const int row = static_cast<int>(std::find(canvas_->document()->sessions()->begin(), canvas_->document()->sessions()->end(), canvas_->currentSession()) -
                                     canvas_->document()->sessions()->begin());
    documentChanged_ = true;
    updatingUINowCounter_++;
    populateSessionList();
    sessions_->setCurrentRow(row);
    updatingUINowCounter_--;
    resetActionStacks();  // they refer to the old map or route
    calculateLapInfo();
    calculateMomentaneousInfoLabelRectangles();
    createLapHistogram();
    drawLapHistogram();
    createLineGraph();
    drawLineGraph();
    canvas_->init();
    canvas_->setCurrentMouseTool(Canvas::MouseTool::AdjustRoute);
    fitMapAfterOpening();
    updateUI();
}

void MainWindow::uploadEvent() {
    if (!canvas_->document() || !canvas_->currentSession()) return;
    const auto configured = [this] { return !applicationSettings_->databaseUrl().isEmpty() && !applicationSettings_->databaseToken().isEmpty(); };
    if (!configured()) DatabaseSettingsForm(applicationSettings_, this).exec();
    if (!configured()) return;
    // The website needs the event's details.
    if (eventFolder().isEmpty() && !editEvent()) return;
    const QString folder = eventFolder();
    if (folder.isEmpty()) {
        QMessageBox::information(this, uploadEvent_->text(), tr("Fill in the details of the event before uploading it."));
        return;
    }
    try {
        std::vector<exporters::DatabaseExporter::MapSource> maps;
        if (database::isEventDocument(folder, eventDocument())) {
            maps = mapsToUpload(folder);
        } else {
            QMessageBox question(QMessageBox::Question, uploadEvent_->text(),
                                 tr("This document is not one of the event's maps. Uploading only this map replaces the maps on the website."), QMessageBox::Cancel, this);
            const QPushButton* add = question.addButton(tr("Add to the event"), QMessageBox::AcceptRole);
            const QPushButton* only = question.addButton(tr("Upload only this map"), QMessageBox::DestructiveRole);
            question.exec();
            if (question.clickedButton() == add) {
                const QString first = database::firstDocument(folder);
                database::addMap(folder, first.isEmpty() ? database::otherDocuments(folder, eventDocument()).value(0) : first, QDir(folder).filePath(eventDocument()));
                maps = mapsToUpload(folder);
            } else if (question.clickedButton() != only) {
                return;
            }
            if (maps.empty()) maps.push_back({canvas_->currentSession(), canvas_->document()->map(), QFileInfo(eventDocument()).completeBaseName() + QStringLiteral(".qrt"), std::nullopt, std::nullopt});
        }
        UploadEventForm(applicationSettings_, maps, folder, this).exec();
    } catch (const fr::Exception& e) {
        QMessageBox::critical(this, uploadEvent_->text(), e.message());
    }
}

QString MainWindow::eventDocument() const {
    const QString fileName = canvas_->document()->fileName();
    return QFileInfo(fileName.isNull() ? databaseDocumentFileName_ : fileName).fileName();
}

std::vector<exporters::DatabaseExporter::MapSource> MainWindow::mapsToUpload(const QString& folder) const {
    const database::EventInfo event = database::readEvent(folder);
    if (event.maps.empty()) return {{canvas_->currentSession(), canvas_->document()->map(), event.mapFile, std::nullopt, std::nullopt}};
    std::vector<exporters::DatabaseExporter::MapSource> result;
    for (size_t i = 0; i < event.maps.size(); i++) {
        const database::EventMap& map = event.maps[i];
        exporters::DatabaseExporter::MapSource source{canvas_->currentSession(), canvas_->document()->map(), map.mapFile.isEmpty() ? map.document : map.mapFile, std::nullopt, std::nullopt};
        if (map.document.compare(eventDocument(), Qt::CaseInsensitive) != 0) {
            const QString fileName = QDir(folder).filePath(map.document);
            if (!QFileInfo(fileName).isFile()) throw Exception(tr("Map %1 is not saved yet. Open it in Edit event, adjust and cut the route and save it.").arg(i + 1));
            const DocumentPtr doc = Document::open(fileName, applicationSettings_->defaultDocumentSettings()->copy());
            if (!doc || !doc->sessions() || doc->sessions()->count() == 0) throw Exception(tr("Could not read the file \"%1\".").arg(map.document));
            source.session = (*doc->sessions())[0];
            source.map = doc->map();
        }
        result.push_back(source);
    }
    return result;
}

void MainWindow::startForMap(const QString& fileName) {
    applicationSettings_->save();  // the other one reads them
    if (!startInstance({QStringLiteral("/map"), QDir::toNativeSeparators(fileName)}))
        QMessageBox::critical(this, editEvent_->text(), tr("Could not open \"%1\" in another window.").arg(QFileInfo(fileName).fileName()));
}

void MainWindow::fitHeader() {
    const std::vector<QWidget*> optional{wordmark_, zoomOutButton_, zoomInButton_};
    for (QWidget* w : optional) w->show();
    for (QToolBar* b : {toolStrip_, toolGroup_, viewBar_}) b->layout()->invalidate();
    for (QWidget* w : optional) {
        zoomGroup_->layout()->invalidate();
        header_->layout()->invalidate();
        if (header_->layout()->sizeHint().width() <= width()) break;
        w->hide();
    }
}

void MainWindow::openEventMap(const QString& fileName) {
    if (QFileInfo(fileName).isFile()) {
        openDocumentWithFileName(fileName, false);
        return;
    }
    const QString folder = QFileInfo(fileName).absolutePath(), document = QFileInfo(fileName).fileName();
    try {
        for (const database::EventMap& map : database::readEvent(folder).maps)
            if (map.document.compare(document, Qt::CaseInsensitive) == 0) return createMapDocument(folder, map);
        throw Exception(tr("Could not read the file \"%1\".").arg(document));
    } catch (const fr::Exception& e) {
        QMessageBox::critical(this, editEvent_->text(), e.message());
    }
}

void MainWindow::createMapDocument(const QString& folder, const database::EventMap& map) {
    const QDir dir(folder);
    const database::EventInfo event = database::readEvent(folder);
    if (map.mapFile.isEmpty()) throw Exception(tr("Could not read the file \"%1\".").arg(map.document));
    CreateNewForm form(QString(), applicationSettings_, this);
    initPersons(form);
    form.setMapImageFileName(dir.filePath(map.mapFile));
    if (const QString routeFile = dir.filePath(event.routeFile); !event.routeFile.isEmpty() && QFileInfo(routeFile).isFile()) {
        form.setRouteFileName(routeFile);
        if (!form.importFiles()) return;
    } else if (form.exec() != QDialog::Accepted) {
        // An event described later may not have the recorded file, and the routes of its other maps may be cut.
        return;
    }
    showNewDocument(form);
    databaseDocumentFileName_ = dir.filePath(map.document);
    updateUI();
}

void MainWindow::initPersons(CreateNewForm& form) {
    if (applicationSettings_->recentPersons().empty()) {
        auto person = std::make_shared<SessionPerson>();
        person->setName(qEnvironmentVariable("USERNAME", qEnvironmentVariable("USER")));
        applicationSettings_->addRecentPerson(person);
    }
    form.setPersons(applicationSettings_->recentPersons());
}

void MainWindow::showNewDocument(const CreateNewForm& form) {
    databaseDocumentFileName_.clear();
    const QFileInfo map(form.mapImageFileName());
    mapSourceName_ = map.fileName();
    mapSourceFolder_ = map.isFile() ? map.absolutePath() : QString();
    routeSourceName_ = QFileInfo(form.routeFileName()).fileName();
    beginWork();
    try {
        openingDocumentNow_ = true;
        applicationSettings_->addRecentPerson(form.person());
        canvas_->setPreventRedraw(true);
        DocumentPtr doc = form.document(applicationSettings_->defaultDocumentSettings()->copy());
        if (!doc) throw Exception(Strings::Error_NewDocument());
        canvas_->setDocument(doc);
        canvas_->setCurrentSession((*doc->sessions())[0]);
        canvas_->currentSession()->sessionInfo()->setPerson(form.person());
        SessionCollection selected;
        selected.add(canvas_->currentSession());
        canvas_->setSelectedSessions(selected);
        initColorRangeIntervals();
        untitledDocumentFileNameProposal_ = form.fileNameProposal();
        documentChanged_ = true;
        updatingUINowCounter_++;
        populateSessionList();
        updatingUINowCounter_--;
        resetActionStacks();
        lapSortOrderColumnIndex_ = 0;
        lapSortOrder_ = SortOrder::Ascending;
        calculateLapInfo();
        calculateMomentaneousInfoLabelRectangles();
        createLapHistogram();
        drawLapHistogram();
        createLineGraph();
        drawLineGraph();
        canvas_->setPreventRedraw(false);
        canvas_->init();
        canvas_->setCurrentMouseTool(Canvas::MouseTool::AdjustRoute);
        fitMapAfterOpening();
        openingDocumentNow_ = false;
    } catch (const std::exception& e) {
        canvas_->setPreventRedraw(false);
        openingDocumentNow_ = false;
        canvas_->setDocument(nullptr);
        showExceptionMessageBox(e, Strings::Error_NewDocument());
        documentChanged_ = false;
    }
    updateUI();
    endWork();
}

std::vector<double> MainWindow::getAutoAdjustColorRangeIntervalPercentages(WaypointAttribute attribute) {
    switch (attribute) {
        case WaypointAttribute::Altitude: return {0.0, 1.0};
        case WaypointAttribute::HeartRate: return {0.1, 1.0};
        case WaypointAttribute::DirectionDeviationToNextLap: return {0.0, 0.9};
        case WaypointAttribute::MapReadingDuration: return {0.0, 1.1};
        default: return {0.1, 0.9};
    }
}

void MainWindow::initColorRangeIntervals() {
    const RoutePtr& route = canvas_->currentSession()->route();
    for (WaypointAttribute attribute : kColorCodingAttributes) {
        if (applicationSettings_->autoAdjustColorRangeInterval()) {
            std::vector<std::optional<double>> values = route->getOrderedValues(attribute, getAutoAdjustColorRangeIntervalPercentages(attribute), TimeSpan(0, 0, 1));
            if (values.size() > 1 && values[0] && values[1]) {
                const double d = *values[1] - *values[0];
                values[0] = *values[0] - 0.1 * d;
                values[0] = std::max(0.0, *values[0]);
                values[1] = *values[1] + 0.1 * d;
                if (attribute == WaypointAttribute::Pace) values[1] = std::min(1800.0, *values[1]);
                if (attribute == WaypointAttribute::DirectionDeviationToNextLap) values[0] = 0.0;
                if (attribute == WaypointAttribute::MapReadingDuration) values[0] = 0.0;
                updateColorRangeInterval(attribute, *values[0], *values[1], true);
            }
        } else {
            const ColorRangePtr& cr =
                applicationSettings_->defaultDocumentSettings()->defaultSessionSettings()->routeLineSettingsCollection().at(attribute)->colorRange();
            updateColorRangeInterval(attribute, cr->startValue(), cr->endValue(), true);
        }
    }
}

// FastRoute: a newly opened map is shown whole. Deferred so that a document opened at startup is fitted to the
// laid-out window; small maps stay at 100 %.
void MainWindow::fitMapAfterOpening() {
    QTimer::singleShot(0, this, [this] {
        if (!canvas_->document()) return;
        canvas_->zoomToFit(1.0);
    });
}

void MainWindow::openDocumentShowDialog() {
    if (documentChanged_ && querySaveDocument() == QMessageBox::Cancel) return;
    const QString filter = Strings::FileFilter_AllQuickRouteFiles() + "|" + Strings::FileFilter_QuickRouteFiles() + "|" +
                           Strings::FileFilter_QuickRoute10Files() + "|" + Strings::FileFilter_JpegFilesExportedFromQuickRoute() + "|" +
                           Strings::FileFilter_AllFiles();
    int filterIndex = 1;
    const QString fileName = showFileDialog(false, Strings::OpenQuickRouteFileTitle(), filter,
                                            initialFolder(static_cast<int>(ApplicationSettings::FileDialogType::OpenDocument)), QString(), &filterIndex);
    if (fileName.isEmpty()) return;
    QuickRouteFileFormat format;
    switch (filterIndex) {
        case 2: format = QuickRouteFileFormat::Qrt; break;
        case 3: format = QuickRouteFileFormat::Xml; break;
        case 4: format = QuickRouteFileFormat::Jpeg; break;
        default: format = Document::getFileFormat(fileName); break;
    }
    openDocumentWithFileName(fileName, format, false);
    setInitialFolder(static_cast<int>(ApplicationSettings::FileDialogType::OpenDocument), fileName);
}

bool MainWindow::openDocumentWithFileName(const QString& fileName, bool querySave) {
    return openDocumentWithFileName(fileName, QuickRouteFileFormat::Unknown, querySave);
}

bool MainWindow::openDocumentWithFileName(const QString& fileNameIn, QuickRouteFileFormat fileFormat, bool querySave) {
    bool result = false;
    if (documentChanged_ && querySave && querySaveDocument() == QMessageBox::Cancel) return result;
    QString fileName = fileNameIn;
    try {
        beginWork();
        openingDocumentNow_ = true;
        canvas_->setPreventRedraw(true);
        DocumentPtr document;
        switch (fileFormat) {
            case QuickRouteFileFormat::Qrt: document = Document::openFromQrt(fileName); break;
            case QuickRouteFileFormat::Xml: document = Document::openFromXml(fileName, applicationSettings_->defaultDocumentSettings()->copy()); break;
            case QuickRouteFileFormat::Jpeg: document = Document::openFromJpeg(fileName, applicationSettings_->defaultDocumentSettings()->copy()); break;
            case QuickRouteFileFormat::Unknown: document = Document::open(fileName, applicationSettings_->defaultDocumentSettings()->copy()); break;
        }
        if (!document) {
            openingDocumentNow_ = false;
            canvas_->setPreventRedraw(false);
            endWork();
            QMessageBox::critical(this, Strings::Error_OpenDocument(), fr::format(Strings::UnrecognizedFileFormat(), fileName));
            return result;
        }
        // FastRoute: a route line in QuickRoute's default colors becomes less transparent.
        document->settings()->defaultSessionSettings()->replaceFaintDefaultColors();
        for (const auto& session : *document->sessions()) session->settings()->replaceFaintDefaultColors();
        // FastRoute: adjust-route colors QuickRoute derived automatically become the opaque red default.
        for (const auto& [a, rls] : document->settings()->defaultSessionSettings()->routeLineSettingsCollection())
            rls->replaceAutomaticMonochromeColor();
        for (const auto& session : *document->sessions())
            for (const auto& [a, rls] : session->settings()->routeLineSettingsCollection()) rls->replaceAutomaticMonochromeColor();
        databaseDocumentFileName_.clear();
        mapSourceName_.clear();
        mapSourceFolder_.clear();
        routeSourceName_.clear();
        canvas_->setDocument(document);
        canvas_->setCurrentSession((*document->sessions())[0]);
        SessionCollection selected;
        selected.add(canvas_->currentSession());
        canvas_->setSelectedSessions(selected);
        updatingUINowCounter_++;
        populateSessionList();
        updatingUINowCounter_--;
        resetActionStacks();
        lapSortOrderColumnIndex_ = 0;
        lapSortOrder_ = SortOrder::Ascending;
        calculateLapInfo();
        calculateMomentaneousInfoLabelRectangles();
        createLapHistogram();
        drawLapHistogram();
        createLineGraph();
        drawLineGraph();
        canvas_->setPreventRedraw(false);
        canvas_->init();
        canvas_->setCurrentMouseTool(Canvas::MouseTool::Pointer);
        fitMapAfterOpening();
        if (document->fileFormat() == QuickRouteFileFormat::Qrt || document->fileFormat() == QuickRouteFileFormat::Jpeg) {
            applicationSettings_->addRecentDocumentFileName(fileName, 10);
            updateRecentDocumentsListInMenu();
        }
        if (document->fileFormat() != QuickRouteFileFormat::Qrt) untitledDocumentFileNameProposal_ = document->fileName() + ".qrt";
        result = true;
    } catch (const std::exception& e) {
        canvas_->setPreventRedraw(false);
        canvas_->setDocument(nullptr);
        showExceptionMessageBox(e, Strings::Error_OpenDocument());
    }
    documentChanged_ = false;
    updateUI();
    openingDocumentNow_ = false;
    endWork();
    return result;
}

void MainWindow::populateSessionList() {
    sessions_->clear();
    for (const auto& session : *canvas_->document()->sessions()) {
        QString text = (session->sessionInfo() && session->sessionInfo()->person()) ? session->sessionInfo()->person()->name() : QString();
        if (text.isEmpty()) text = QString::number(sessions_->count() + 1);
        auto* item = new QListWidgetItem(text, sessions_);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(canvas_->selectedSessions().contains(session) ? Qt::Checked : Qt::Unchecked);
    }
    if (sessions_->count() > 0) sessions_->setCurrentRow(0);
}

void MainWindow::saveDocument() {
    if (!canvas_->document()) return;
    if (canvas_->document()->fileName().isNull() && !databaseDocumentFileName_.isEmpty() && !QFileInfo::exists(databaseDocumentFileName_))
        saveDocumentWithFileName(databaseDocumentFileName_);
    else if (canvas_->document()->fileName().isNull() || canvas_->document()->fileFormat() != QuickRouteFileFormat::Qrt)
        saveDocumentShowDialog();
    else
        saveDocumentWithFileName(canvas_->document()->fileName());
}

void MainWindow::saveDocumentShowDialog() {
    const DocumentPtr& doc = canvas_->document();
    if (!doc) return;
    const QString proposal = (!doc->fileName().isNull() && doc->fileFormat() == QuickRouteFileFormat::Qrt) ? QFileInfo(doc->fileName()).fileName()
                                                                                                          : untitledDocumentFileNameProposal_;
    QString dir = !doc->fileName().isNull() ? QFileInfo(doc->fileName()).absolutePath()
                  : !databaseDocumentFileName_.isEmpty() ? QFileInfo(databaseDocumentFileName_).absolutePath()
                  : !mapSourceFolder_.isEmpty() ? mapSourceFolder_
                                            : initialFolder(static_cast<int>(ApplicationSettings::FileDialogType::SaveDocument));
    int filterIndex = 1;
    const QString fileName = showFileDialog(true, Strings::SaveAsTitle(), Strings::FileFilter_QuickRouteFiles(), dir,
                                            dir.isEmpty() ? proposal : QDir(dir).filePath(QFileInfo(proposal).fileName()), &filterIndex);
    if (fileName.isEmpty()) return;
    saveDocumentWithFileName(fileName);
    setInitialFolder(static_cast<int>(ApplicationSettings::FileDialogType::SaveDocument), fileName);
    updateUI();
}

void MainWindow::saveDocumentWithFileName(const QString& fileName) {
    beginWork();
    try {
        canvas_->document()->save(fileName);
        documentChanged_ = false;
        applicationSettings_->addRecentDocumentFileName(fileName, 10);
        updateRecentDocumentsListInMenu();
        updateUI();
    } catch (const std::exception& e) {
        showExceptionMessageBox(e, Strings::Error_SaveDocument());
    }
    endWork();
}

int MainWindow::querySaveDocument() {
    const DocumentPtr& doc = canvas_->document();
    const QString name = (!doc || doc->fileName().isNull()) ? Strings::Untitled() : QFileInfo(doc->fileName()).fileName();
    const int result = QMessageBox::warning(this, QStringLiteral("FastRoute"), fr::format(Strings::PromptSaveChanges(), name),
                                            QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel);
    if (result == QMessageBox::Yes) saveDocument();
    return result;
}

// -----------------------------------------------------------------------------------------------
// Export

void MainWindow::exportImage() {
    if (!canvas_->document()) return;
    int filterIndex = 1;
    const QString filter = Strings::FileFilter_JpegFiles() + "|" + Strings::FileFilter_PngFiles() + "|" + Strings::FileFilter_TiffFiles();
    const QString dir = initialFolder(static_cast<int>(ApplicationSettings::FileDialogType::ExportFile));
    const QString fileName = showFileDialog(true, Strings::ExportImageTitle(), filter, dir,
                                            dir.isEmpty() ? fileNameProposalBase() : QDir(dir).filePath(fileNameProposalBase()), &filterIndex);
    if (fileName.isEmpty()) return;
    try {
        const DocumentPtr doc = canvas_->document();
        const SizeCalculatorDelegate sizeCalculator = [doc](double percentualSize) { return doc->calculateImageForExportSize(percentualSize); };
        IImageEncodingInfoPtr encodingInfo;
        double percentualImageSize = 1.0;
        bool accepted = false;
        bool isJpeg = false;
        double quality = 0.8;
        if (filterIndex == 1) {
            ExportImageSizeAndQualitySelector dlg(this);
            dlg.setSizeCalculator(sizeCalculator);
            dlg.setPercentualImageSize(1.0);
            dlg.setImageQuality(0.8);
            accepted = dlg.exec() == QDialog::Accepted;
            percentualImageSize = dlg.percentualImageSize();
            quality = dlg.imageQuality();
            encodingInfo = std::make_shared<JpegEncodingInfo>(quality);
            isJpeg = true;
        } else {
            ExportImageSizeSelector dlg(this);
            dlg.setSizeCalculator(sizeCalculator);
            dlg.setPercentualImageSize(1.0);
            accepted = dlg.exec() == QDialog::Accepted;
            percentualImageSize = dlg.percentualImageSize();
            if (filterIndex == 2)
                encodingInfo = std::make_shared<PngEncodingInfo>();
            else
                encodingInfo = std::make_shared<TiffEncodingInfo>();
        }
        if (!accepted) return;
        beginWork();
        {
            QFile file(fileName);
            if (!file.open(QIODevice::WriteOnly)) throw Exception(file.errorString());
            auto props = std::make_shared<exporters::ImageExporterProperties>();
            props->setEncodingInfo(encodingInfo);
            props->setRouteDrawingMode(Document::RouteDrawingMode::Extended);
            props->setColorCodingAttribute(selectedColorCodingAttribute());
            props->setSecondaryColorCodingAttribute(selectedSecondaryColorCodingAttribute());
            props->setPercentualSize(percentualImageSize);
            props->setColorRangeProperties(getCurrentColorRangeProperties());
            auto selected = std::make_shared<SessionCollection>(canvas_->selectedSessions());
            exporters::ImageExporter exporter(doc, selected, &file);
            exporter.setProperties(props);
            exporter.export_();
            file.close();
        }
        applicationSettings_->setExportImagePercentualImageSize(percentualImageSize);
        if (isJpeg) applicationSettings_->setExportImageQuality(quality);
        setInitialFolder(static_cast<int>(ApplicationSettings::FileDialogType::ExportImage), fileName);
        endWork();
    } catch (const std::exception& e) {
        if (workLevel_ > 0) endWork();
        showExceptionMessageBox(e, Strings::Error_ExportImage());
    }
}

void MainWindow::exportGpx() {
    if (!canvas_->document()) return;
    int filterIndex = 1;
    const QString dir = initialFolder(static_cast<int>(ApplicationSettings::FileDialogType::ExportFile));
    const QString fileName = showFileDialog(true, Strings::ExportGPXTitle(), Strings::FileFilter_GpxFiles(), dir,
                                            dir.isEmpty() ? fileNameProposalBase() : QDir(dir).filePath(fileNameProposalBase()), &filterIndex);
    if (fileName.isEmpty()) return;
    try {
        beginWork();
        QFile file(fileName);
        if (!file.open(QIODevice::WriteOnly)) throw Exception(file.errorString());
        exporters::GpxExporter exporter(canvas_->currentSession(), &file);
        exporter.export_();
        file.close();
        // (sic) the original stores the folder under ExportImage
        setInitialFolder(static_cast<int>(ApplicationSettings::FileDialogType::ExportImage), fileName);
        endWork();
    } catch (const std::exception& e) {
        endWork();
        showExceptionMessageBox(e, Strings::Error_ExportRoute());
    }
}

namespace {
std::shared_ptr<exporters::KmlProperties> kmlPropertiesFromSettings(const ApplicationSettings& s) {
    auto p = exporters::KmlProperties::fromJson(s.exportKmlPropertiesJson());
    return p ? p : std::make_shared<exporters::KmlProperties>();
}
}  // namespace

void MainWindow::exportKmz() {
    if (!canvas_->document()) return;
    KmlPropertySelectorDialog dlg(kmlPropertiesFromSettings(*applicationSettings_), this);
    if (dlg.exec() != QDialog::Accepted) return;
    int filterIndex = 1;
    const QString dir = initialFolder(static_cast<int>(ApplicationSettings::FileDialogType::ExportFile));
    const QString fileName = showFileDialog(true, Strings::ExportKMZTitle(), Strings::FileFilter_KmzFiles(), dir,
                                            dir.isEmpty() ? fileNameProposalBase() : QDir(dir).filePath(fileNameProposalBase()), &filterIndex);
    if (fileName.isEmpty()) return;
    try {
        beginWork();
        applicationSettings_->setExportKmlPropertiesJson(dlg.properties()->toJson());
        QFile file(fileName);
        if (!file.open(QIODevice::WriteOnly)) throw Exception(file.errorString());
        auto props = std::make_shared<exporters::ImageExporterProperties>();
        props->setColorCodingAttribute(selectedColorCodingAttribute());
        props->setSecondaryColorCodingAttribute(selectedSecondaryColorCodingAttribute());
        props->setColorRangeProperties(getCurrentColorRangeProperties());
        auto imageExporter = std::make_shared<exporters::ImageExporter>(canvas_->document());
        imageExporter->setProperties(props);
        exporters::KmlExporter kmlExporter(canvas_->document(), imageExporter, &file);
        kmlExporter.setKmlProperties(dlg.properties());
        kmlExporter.exportKmz(QDir::temp().filePath("FastRoute_kmz_" + QString::number(QDateTime::currentMSecsSinceEpoch())) + "/");
        file.close();
        setInitialFolder(static_cast<int>(ApplicationSettings::FileDialogType::ExportFile), fileName);
        endWork();
    } catch (const std::exception& e) {
        endWork();
        showExceptionMessageBox(e, Strings::Error_ExportRoute());
    }
}

void MainWindow::exportRouteData() {
    if (!canvas_->document()) return;
    auto settings = exporters::ExportRouteDataSettings::fromJson(applicationSettings_->exportRouteDataSettingsJson());
    if (!settings) settings = std::make_shared<exporters::ExportRouteDataSettings>();
    ExportRouteDataDialog dlg(settings, this);
    if (dlg.exec() != QDialog::Accepted) return;
    int filterIndex = 1;
    const QString dir = initialFolder(static_cast<int>(ApplicationSettings::FileDialogType::ExportFile));
    const QString fileName = showFileDialog(true, Strings::ExportRouteDataTitle(), Strings::FileFilter_RouteDataFiles(), dir,
                                            dir.isEmpty() ? fileNameProposalBase() : QDir(dir).filePath(fileNameProposalBase()), &filterIndex);
    if (!fileName.isEmpty()) {
        try {
            beginWork();
            QFile file(fileName);
            if (!file.open(QIODevice::WriteOnly)) throw Exception(file.errorString());
            exporters::RouteDataExporter exporter(canvas_->currentSession(), &file);
            exporter.setSettings(dlg.settings());
            exporter.export_();
            file.close();
            setInitialFolder(static_cast<int>(ApplicationSettings::FileDialogType::ExportFile), fileName);
            endWork();
        } catch (const std::exception& e) {
            endWork();
            showExceptionMessageBox(e, Strings::Error_ExportRoute());
        }
    }
    applicationSettings_->setExportRouteDataSettingsJson(dlg.settings()->toJson());
}

std::shared_ptr<exporters::ColorRangeProperties> MainWindow::getCurrentColorRangeProperties() const {
    const ColorRangePtr& cr = colorRangeIntervalSlider_->colorRange();
    const WaypointAttribute attribute = selectedColorCodingAttribute();
    auto p = std::make_shared<exporters::ColorRangeProperties>();
    p->setNumericConverter(getNumericConverterFromWaypointAttribute(attribute));
    p->setScaleCreator(createScaleCreatorLikeSlider(cr ? cr->startValue() : 0.0, cr ? cr->endValue() : 1.0, 10));
    p->setScaleCaption(WaypointAttributeString(attribute).name());
    p->setScaleUnit(WaypointAttributeString(attribute).unit());
    return p;
}

void MainWindow::openKmzInGoogleEarth(const QByteArray& kmz) {
    // GoogleEarthUtil.OpenInGoogleEarth: FastRoute writes a temp .kmz and opens it with the default handler.
    const QString dir = QDir::temp().filePath("FastRoute");
    QDir().mkpath(dir);
    const QString fileName = QDir(dir).filePath("QuickRoute_" + QString::number(QDateTime::currentMSecsSinceEpoch()) + ".kmz");
    QFile f(fileName);
    if (!f.open(QIODevice::WriteOnly)) throw Exception(f.errorString());
    f.write(kmz);
    f.close();
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(fileName))) throw Exception(Strings::Error_GoogleEarthNotInstalledMessage());
}

void MainWindow::openInGoogleEarth(const QString& documentFileName, std::optional<WaypointAttribute> colorCodingAttribute,
                                   std::optional<WaypointAttribute> secondaryColorCodingAttribute,
                                   const std::shared_ptr<exporters::ColorRangeProperties>& colorRangeProperties) {
    try {
        DocumentPtr document = Document::open(documentFileName);
        if (!document) throw Exception(Strings::Error_InvalidQuickRouteFile());
        openInGoogleEarth(document, colorCodingAttribute, secondaryColorCodingAttribute, colorRangeProperties);
    } catch (const std::exception&) {
        QMessageBox::critical(this, Strings::OpenInGoogleEarth(), Strings::Error_InvalidQuickRouteFile());
    }
}

void MainWindow::openInGoogleEarth(const DocumentPtr& document, std::optional<WaypointAttribute> colorCodingAttribute,
                                   std::optional<WaypointAttribute> secondaryColorCodingAttribute,
                                   std::shared_ptr<exporters::ColorRangeProperties> colorRangeProperties) {
    if (!document) throw Exception("document");
    if (!colorCodingAttribute) colorCodingAttribute = selectedColorCodingAttribute();
    if (!colorRangeProperties) colorRangeProperties = getCurrentColorRangeProperties();
    KmlPropertySelectorDialog dlg(kmlPropertiesFromSettings(*applicationSettings_), this);
    dlg.setDialogTitle(Strings::OpenInGoogleEarth());
    if (dlg.exec() != QDialog::Accepted) return;
    beginWork();
    try {
        applicationSettings_->setExportKmlPropertiesJson(dlg.properties()->toJson());
        QBuffer buffer;
        buffer.open(QIODevice::WriteOnly);
        auto props = std::make_shared<exporters::ImageExporterProperties>();
        props->setColorCodingAttribute(*colorCodingAttribute);
        props->setSecondaryColorCodingAttribute(secondaryColorCodingAttribute);
        props->setColorRangeProperties(colorRangeProperties);
        auto imageExporter = std::make_shared<exporters::ImageExporter>(document);
        imageExporter->setProperties(props);
        exporters::KmlExporter kmlExporter(document, imageExporter, &buffer);
        kmlExporter.setKmlProperties(dlg.properties());
        kmlExporter.exportKmz(QDir::temp().filePath("FastRoute_kmz_" + QString::number(QDateTime::currentMSecsSinceEpoch())) + "/");
        buffer.close();
        openKmzInGoogleEarth(buffer.data());
        endWork();
    } catch (const std::exception& e) {
        endWork();
        showExceptionMessageBox(Strings::Error_GoogleEarthNotInstalledMessage(), e, Strings::Error_GoogleEarthNotInstalledTitle());
    }
}

void MainWindow::openMultipleFilesInGoogleEarth() {
    std::vector<QString> initial;
    if (canvas_->document() && !canvas_->document()->fileName().isNull()) initial.push_back(canvas_->document()->fileName());
    auto props = exporters::KmlMultipleFileExporterProperties::fromJson(applicationSettings_->exportKmlMultipleFilePropertiesJson());
    if (!props) props = std::make_shared<exporters::KmlMultipleFileExporterProperties>();
    OpenMultipleFilesInGoogleEarthDialog dlg(initial, props, this);
    if (dlg.exec() != QDialog::Accepted) return;
    beginWork();
    applicationSettings_->setExportKmlMultipleFilePropertiesJson(dlg.multipleFileProperties()->toJson());
    // DownloadFilesToTempDirectory
    struct DownloadedFile {
        QString localFileName, url;
        bool isDownloaded() const { return !url.isEmpty(); }
        QString fileName() const { return isDownloaded() ? url : localFileName; }
    };
    std::vector<DownloadedFile> files;
    for (const QString& name : dlg.fileNames()) {
        if (name.startsWith("http")) {
            try {
                const QByteArray data = detail::downloadUrl(name);
                const QString local = QDir::temp().filePath("FastRoute_" + QString::number(QDateTime::currentMSecsSinceEpoch()) + "_" +
                                                            QString::number(files.size()) + "." + QFileInfo(QUrl(name).path()).suffix());
                QFile f(local);
                if (f.open(QIODevice::WriteOnly)) {
                    f.write(data);
                    f.close();
                    files.push_back({local, name});
                }
            } catch (const std::exception& e) {
                showExceptionMessageBox(e, QStringLiteral("FastRoute"));
            }
        } else {
            files.push_back({name, QString()});
        }
    }
    try {
        QStringList localNames;
        for (const auto& f : files) localNames << f.localFileName;
        exporters::KmlMultipleFilesExporter exporter(localNames, dlg.multipleFileProperties());
        if (!exporter.document()) {
            QMessageBox::critical(this, Strings::OpenMultipleFilesInGoogleEarth(), Strings::MultipleFileExporterNoValidFiles());
        } else {
            QBuffer buffer;
            buffer.open(QIODevice::WriteOnly);
            exporter.exportKmz(&buffer);
            int result = QMessageBox::Ok;
            if (!exporter.invalidFileNames().empty()) {
                QStringList invalid;
                for (const auto& n : exporter.invalidFileNames())
                    for (const auto& f : files)
                        if (f.localFileName == n) invalid << f.fileName();
                result = QMessageBox::warning(this, Strings::OpenMultipleFilesInGoogleEarth(),
                                              fr::format(Strings::MultipleFileExporterSomeInvalidFiles(), invalid.join("\n")),
                                              QMessageBox::Ok | QMessageBox::Cancel);
            }
            if (result == QMessageBox::Ok) openKmzInGoogleEarth(buffer.data());
        }
    } catch (const std::exception& e) {
        showExceptionMessageBox(Strings::Error_GoogleEarthNotInstalledMessage(), e, Strings::Error_GoogleEarthNotInstalledTitle());
    }
    for (const auto& f : files)
        if (f.isDownloaded()) QFile::remove(f.localFileName);
    endWork();
}

// -----------------------------------------------------------------------------------------------
// Undo / redo / actions

void MainWindow::undo() {
    if (!undoStack_.empty()) {
        auto action = undoStack_.back();
        undoStack_.pop_back();
        redoStack_.push_back(action);
        action->undo();
        updateAfterUndoRedo(action);
    }
}

void MainWindow::redo() {
    if (!redoStack_.empty()) {
        auto action = redoStack_.back();
        redoStack_.pop_back();
        undoStack_.push_back(action);
        action->execute();
        updateAfterUndoRedo(action);
    }
}

void MainWindow::changeStartTime() {
    if (!canvas_->currentSession()) return;
    TimeDialog dlg(this);
    dlg.setInitialTime(canvas_->currentSession()->route()->firstWaypoint()->time());
    if (dlg.exec() == QDialog::Accepted) {
        const TimeSpan offset = dlg.time() - canvas_->currentSession()->route()->firstWaypoint()->time();
        auto action = std::make_shared<actions::AddTimeOffsetToSessionAction>(canvas_->currentSession(), offset);
        action->execute();
        handleAction(action);
    }
}

void MainWindow::addActionToUndoStack(const actions::IActionPtr& action) {
    undoStack_.push_back(action);
    redoStack_.clear();
}

void MainWindow::resetActionStacks() {
    undoStack_.clear();
    redoStack_.clear();
}

void MainWindow::updateAfterUndoRedo(const actions::IActionPtr& action) {
    updatingUINowCounter_++;
    updateAfterAction(action);
    canvas_->drawMap(Canvas::Route | Canvas::Markers);
    updatingUINowCounter_--;
    updateUI();
}

void MainWindow::updateAfterAction(const actions::IActionPtr& action) {
    auto* a = action.get();
    const bool lapsChanged = dynamic_cast<actions::AddLapAction*>(a) || dynamic_cast<actions::EditLapAction*>(a) ||
                             dynamic_cast<actions::DeleteLapAction*>(a) || dynamic_cast<actions::CutRouteAction*>(a) ||
                             dynamic_cast<actions::TrimRouteAndAddLapsAction*>(a) || dynamic_cast<actions::AddTimeOffsetToSessionAction*>(a);
    const bool routeChanged = dynamic_cast<actions::CutRouteAction*>(a) || dynamic_cast<actions::TrimRouteAndAddLapsAction*>(a) ||
                              dynamic_cast<actions::AddTimeOffsetToSessionAction*>(a);
    if (lapsChanged) {
        canvas_->currentSession()->initialize(routeChanged);
        updatingUINowCounter_++;
        calculateLapInfo();
        updatingUINowCounter_--;
        alphaAdjustSelectedLap();
        createLapHistogram();
        drawLapHistogram();
        createLineGraph();
        drawLineGraph();
    }
    if (dynamic_cast<actions::TransformMapAction*>(a)) {
        canvas_->init();
        fitMapAfterOpening();
    }
}

void MainWindow::handleAction(const actions::IActionPtr& action) {
    addActionToUndoStack(action);
    documentChanged_ = true;
    updateAfterAction(action);
    updateUI();
}

// -----------------------------------------------------------------------------------------------
// UpdateUI

QIcon MainWindow::createRouteLineMaskColorImage(const QColor& maskColor) const {
    QImage image(16, 16, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter g(&image);
    const QRect rect(0, 0, image.width(), image.height());
    Gradient::fillCheckerboardRectangle(g, rect, 8);
    g.fillRect(rect, maskColor);
    g.setPen(Qt::gray);
    g.drawRect(0, 0, image.width() - 1, image.height() - 1);
    g.end();
    return QIcon(QPixmap::fromImage(image));
}

void MainWindow::updateUI() {
    if (updatingUINow()) return;
    updatingUINowCounter_++;
    const DocumentPtr& doc = canvas_->document();
    const bool hasDoc = doc != nullptr;
    if (hasDoc)
        setWindowTitle((!doc->fileName().isNull()                ? QFileInfo(doc->fileName()).fileName()
                        : !databaseDocumentFileName_.isEmpty() ? QFileInfo(databaseDocumentFileName_).fileName()
                                                               : Strings::Untitled()) + " - " + QStringLiteral("FastRoute"));
    else
        setWindowTitle(QStringLiteral("FastRoute"));
    menuFileSave_->setEnabled(hasDoc);
    menuFileSaveAs_->setEnabled(hasDoc);
    menuFileImportSessions_->setEnabled(hasDoc);
    menuFileExport_->setEnabled(hasDoc);
    exportButton_->setEnabled(hasDoc);
    menuEdit_->menuAction()->setVisible(hasDoc);
    menuEditUndo_->setEnabled(!undoStack_.empty());
    menuEditRedo_->setEnabled(!redoStack_.empty());
    menuEditChangeStartTime_->setEnabled(hasDoc);
    menuToolsOpenInGoogleEarth_->setEnabled(hasDoc);
    menuViewRightPanelVisible_->setEnabled(hasDoc);
    menuViewBottomPanelVisible_->setEnabled(hasDoc);
    toolStripSave_->setEnabled(hasDoc);
    manipulateMap_->setVisible(hasDoc);
    editEvent_->setVisible(hasDoc);
    uploadEvent_->setVisible(hasDoc);
    toolStripUndo_->setEnabled(!undoStack_.empty());
    toolStripRedo_->setEnabled(!redoStack_.empty());
    toolStripZoom_->setEnabled(hasDoc);
    toolStripZoom_->setCurrentText(QString("%1 %").arg(std::lround(canvas_->zoom() * 100.0)));
    for (QAction* a : {toolStripToolPointer_, toolStripToolAdjustRoute_, toolStripToolZoomIn_, toolStripToolZoomOut_, toolStripToolCut_,
                       toolStripToolLap_})
        a->setVisible(hasDoc);
    toolGroup_->setVisible(hasDoc);
    zoomGroup_->setVisible(hasDoc);
    // The Adjust route tool draws a single-colored line: only its width and color apply then.
    {
        const bool adjusting = canvas_->currentMouseTool() == Canvas::MouseTool::AdjustRoute;
        for (QWidget* w : colorCodingOnlyWidgets_) w->setVisible(!adjusting);
        monochromeColorButton_->setVisible(adjusting);
    }
    const auto tool = canvas_->currentMouseTool();
    toolStripToolPointer_->setChecked(tool == Canvas::MouseTool::Pointer);
    toolStripToolAdjustRoute_->setChecked(tool == Canvas::MouseTool::AdjustRoute);
    toolStripToolZoomIn_->setChecked(tool == Canvas::MouseTool::ZoomIn);
    toolStripToolZoomOut_->setChecked(tool == Canvas::MouseTool::ZoomOut);
    toolStripToolCut_->setChecked(tool == Canvas::MouseTool::Cut);
    toolStripToolLap_->setChecked(tool == Canvas::MouseTool::Lap);
    tstSeparator4_->setVisible(hasDoc);
    toolStripOpenInGoogleEarth_->setVisible(hasDoc);
    tstToolsSeparator_->setVisible(hasDoc);
    toolStripRightPanelVisible_->setVisible(hasDoc);
    toolStripBottomPanelVisible_->setVisible(hasDoc);
    toolStripRightPanelVisible_->setChecked(applicationSettings_->rightPanelVisible());
    toolStripBottomPanelVisible_->setChecked(applicationSettings_->bottomPanelVisible());
    menuViewRightPanelVisible_->setChecked(applicationSettings_->rightPanelVisible());
    menuViewBottomPanelVisible_->setChecked(applicationSettings_->bottomPanelVisible());
    toolStripAutoAdjustColorRangeInterval_->setChecked(applicationSettings_->autoAdjustColorRangeInterval());
    routeStyleCard_->setVisible(hasDoc);
    if (hasDoc && canvas_->currentSession()) {
        const WaypointAttribute attribute = selectedColorCodingAttribute();
        const RouteLineSettingsPtr rls = canvas_->currentSession()->settings()->routeLineSettingsCollection().at(attribute);
        ColorRangeIntervalSlider* slider = colorRangeIntervalSlider_;
        const auto& crs = doc->settings()->colorRangeIntervalSliderSettings().at(attribute);
        slider->setPreventRedraw(true);
        switch (attribute) {
            case WaypointAttribute::Pace:
                slider->setScaleCreator(std::make_shared<numeric::TimeScaleCreator>(crs->minValue(), crs->maxValue(), 20, false));
                slider->setNumericConverter(std::make_shared<numeric::TimeConverter>(numeric::TimeConverter::TimeConverterType::ElapsedTime));
                break;
            case WaypointAttribute::Speed:
                slider->setScaleCreator(std::make_shared<numeric::DoubleScaleCreator>(crs->minValue(), crs->maxValue(), 20, false));
                slider->setNumericConverter(std::make_shared<numeric::NumericConverter>());
                break;
            case WaypointAttribute::HeartRate:
            case WaypointAttribute::Altitude:
                slider->setScaleCreator(std::make_shared<numeric::DoubleScaleCreator>(crs->minValue(), crs->maxValue(), 20, false));
                slider->setNumericConverter(std::make_shared<numeric::IntConverter>());
                break;
            case WaypointAttribute::DirectionDeviationToNextLap: {
                slider->setScaleCreator(std::make_shared<numeric::DoubleScaleCreator>(crs->minValue(), crs->maxValue(), 20, false));
                auto c = std::make_shared<numeric::NumericConverter>();
                c->setNoOfDecimals(0);
                slider->setNumericConverter(c);
                break;
            }
            case WaypointAttribute::MapReadingDuration:
                slider->setScaleCreator(std::make_shared<numeric::TimeScaleCreator>(crs->minValue(), crs->maxValue(), 5, false));
                slider->setNumericConverter(std::make_shared<numeric::TimeConverter>(numeric::TimeConverter::TimeConverterType::ElapsedTime));
                break;
            default:
                break;
        }
        slider->setColorRange(rls->colorRange());
        slider->setMinValue(crs->minValue());
        slider->setMaxValue(crs->maxValue());
        slider->setAlphaAdjustment(rls->alphaAdjustment());
        slider->setPreventRedraw(false);
        setSelectedColorCodingAttribute(canvas_->colorCodingAttribute());
        setSelectedSecondaryColorCodingAttribute(canvas_->secondaryColorCodingAttribute());
        colorRangeStartValue_->setText(formatColorRangeValue(rls->colorRange()->startValue()));
        colorRangeEndValue_->setText(formatColorRangeValue(rls->colorRange()->endValue()));
        routeLineMaskWidth_->setValue(rls->maskWidth());
        routeLineWidth_->setValue(tool == Canvas::MouseTool::AdjustRoute ? rls->monochromeWidth() : rls->width());
        routeLineMaskVisible_->setChecked(rls->maskVisible());
        routeLineMaskColorButton_->setIcon(createRouteLineMaskColorImage(tool == Canvas::MouseTool::AdjustRoute ? rls->monochromeColor() : rls->maskColor()));
        gradientAlphaAdjustment_->setValue(static_cast<int>(rls->alphaAdjustment() * 10.0));
        canvas_->setRouteLineSettings(rls);
        slider->update();
        const numeric::TimeConverter timeConverter(numeric::TimeConverter::TimeConverterType::ElapsedTime);
        smoothingIntervalLength_->setText(timeConverter.toString(doc->settings()->defaultSessionSettings()->smoothingIntervals().at(attribute).length()));
        smoothingIntervalLength_->setToolTip(fr::format(Strings::SmoothingIntervalForX(), colorCodingAttributes_->currentText().toLower()));
        circleTimeRadius_->setText(QString::number(doc->settings()->defaultSessionSettings()->circleTimeRadius()));
        if (slider->numericConverter())
            lapHistogramBinWidth_->setText(slider->numericConverter()->toString(doc->settings()->lapHistogramSettings().at(attribute)->binWidth()));
    }
    canvas_->setVisible(hasDoc);
    verticalSplitter_->setVisible(hasDoc);
    emptyState_->setVisible(!hasDoc);
    const bool right = hasDoc && applicationSettings_->rightPanelVisible();
    rightPanel_->setVisible(right);
    sessionPanel_->setVisible(hasDoc && doc->sessions()->count() > 1);

    bottomPanel_->setVisible(hasDoc && applicationSettings_->bottomPanelVisible());
    // FastRoute: QSplitter gives a pane that was hidden before the first layout a size of 0 when it is
    // shown later; restore sensible default sizes (same proportions as the original designer layout).
    if (right) {
        QList<int> sizes = horizontalSplitter_->sizes();
        if (sizes.size() == 2 && sizes[1] == 0) {
            const int total = sizes[0] + sizes[1];
            const int w = std::min(total / 2, std::max(300, total / 4));
            horizontalSplitter_->setSizes({total - w, w});
        }
    }
    if (bottomPanel_->isVisible()) {
        QList<int> sizes = verticalSplitter_->sizes();
        if (sizes.size() == 2 && sizes[1] == 0) {
            const int total = sizes[0] + sizes[1];
            const int h = std::min(total / 2, kDefaultGraphHeight);
            verticalSplitter_->setSizes({total - h, h});
        }
    }
    switch (tool) {
        case Canvas::MouseTool::Lap: lineGraph_->setCursor(Canvas::getCursor(Canvas::MouseTool::Lap)); break;
        case Canvas::MouseTool::Cut: lineGraph_->setCursor(Canvas::getCursor(Canvas::MouseTool::Cut)); break;
        default: lineGraph_->setCursor(Qt::ArrowCursor); break;
    }
    momentaneousInfoPanel_->setVisible(hasDoc);
    // FastRoute: QSplitter keeps a zero size for panels that were hidden while the window was laid out.
    QTimer::singleShot(0, this, [this] {
        QList<int> h = horizontalSplitter_->sizes();
        if (rightPanel_->isVisible() && h.size() == 2 && h[1] < 50) {
            const int total = h[0] + h[1];
            horizontalSplitter_->setSizes({std::max(0, total - 300), 300});
        }
        QList<int> v = verticalSplitter_->sizes();
        if (bottomPanel_->isVisible() && v.size() == 2 && v[1] < 50) {
            const int total = v[0] + v[1];
            verticalSplitter_->setSizes({std::max(0, total - kDefaultGraphHeight), kDefaultGraphHeight});
        }
    });
    updatingUINowCounter_--;
    QTimer::singleShot(0, this, &MainWindow::fitHeader);  // when the toolbars know their new size
}

void MainWindow::setRouteStyleExpanded(bool expanded) {
    routeStyleBody_->setVisible(expanded);
    routeStyleChevron_->setIcon(theme::icon(expanded ? "chevron-up" : "chevron-down"));
}

void MainWindow::setMouseTool(Canvas::MouseTool tool) {
    canvas_->setCurrentMouseTool(tool);
    updateUI();
}

// -----------------------------------------------------------------------------------------------
// Lap grid

int MainWindow::selectedLapRow() const {
    const QModelIndexList rows = laps_->selectionModel() ? laps_->selectionModel()->selectedRows() : QModelIndexList();
    return rows.isEmpty() ? -1 : rows.first().row();
}

void MainWindow::selectLapRow(int row) {
    updatingUINowCounter_++;
    const QModelIndex idx = lapModel_->index(row, 0);
    if (idx.isValid()) {
        laps_->selectionModel()->setCurrentIndex(idx, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
        laps_->scrollTo(idx);
    } else {
        laps_->selectionModel()->clearSelection();
    }
    updatingUINowCounter_--;
}

// Detail lines of an expanded lap span the whole row.
void MainWindow::spanLapDetailRows() {
    for (int r = 0; r < lapModel_->rowCount(); r++) {
        const QModelIndex parent = lapModel_->index(r, 0);
        for (int d = 0; d < lapModel_->rowCount(parent); d++) laps_->setFirstColumnSpanned(d, parent, true);
    }
}

void MainWindow::calculateLapInfo() {
    const SessionPtr session = canvas_->currentSession();
    if (!session) return;
    const RoutePtr& route = session->route();
    OptPL lastPL = ParameterizedLocation::start();
    lapInfoList_.clear();
    auto& lapTypes = applicationSettings_->lapPropertyTypes();
    const auto retriever = ExternalRoutePropertyRetriever(session->settings()).delegate();
    const auto createProperty = [&](const QString& type, const rp::RouteLocations& locations, const rp::RetrieveExternalPropertyDelegate& r) {
        rp::RoutePropertyPtr p;
        try {
            p = rp::RoutePropertyTypes::create(type, session, locations, r);
        } catch (const std::exception&) {
        }
        // FastRoute: no shared RoutePropertyCacheManager here. The original declares one in Main but never
        // hands it to the properties; sharing it across documents/route edits returned stale values and
        // out-of-range locations (crash when opening a second document).
        return p;
    };
    for (int i = 0; i < session->laps()->count(); i++) {
        const LapPtr& lap = (*session->laps())[i];
        const OptPL pl = route->getParameterizedLocationFromTime(lap->time(), lastPL, ParameterizedLocation::Direction::Forward);
        if (lap->lapType() != LapType::Start && i > 0) {
            auto lapInfo = std::make_shared<LapInfo>();
            lapInfo->setLapType(lap->lapType());
            lapInfo->setIndex(i);
            const rp::RouteLocations locations(lastPL, pl);
            for (const auto& t : lapTypes) {
                if (!t.selected) continue;
                auto p = createProperty(t.routePropertyType, locations, retriever);
                lapInfo->addProperty(p ? p : std::make_shared<rp::BlankRouteProperty>());
            }
            if (session->laps()->count() > 2) lapInfoList_.push_back(lapInfo);
        }
        lastPL = pl;
    }
    auto total = std::make_shared<LapInfo>();
    total->setLapType(LapType::Stop);
    total->setIndex(-1);
    for (const auto& t : lapTypes) {
        if (!t.selected) continue;
        const rp::RoutePropertyTypeInfo* info = rp::RoutePropertyTypes::find(t.routePropertyType);
        rp::RoutePropertyPtr p;
        if (info && info->kind == rp::RoutePropertyKind::Span) {
            if (!info->routeFromStartPropertyType.isEmpty())
                p = createProperty(info->routeFromStartPropertyType, rp::RouteLocations(OptPL(route->lastPL())), retriever);
        } else if (info && info->kind == rp::RoutePropertyKind::FromStart) {
            p = createProperty(t.routePropertyType, rp::RouteLocations(OptPL(route->lastPL())), retriever);
        }
        total->addProperty(p ? p : std::make_shared<rp::BlankRouteProperty>());
    }
    lapInfoList_.push_back(total);

    updatingUINowCounter_++;
    lapModel_->reset(static_cast<int>(lapInfoList_.size()), lapInfoList_.empty() ? 0 : static_cast<int>(lapInfoList_[0]->getProperties().size()));
    updatingUINowCounter_--;
    setLapGridHeaders();
    sortLapGrid();
    lapModel_->refresh();
    // AutoSizeColumnsMode.AllCellsExceptHeader
    {
        QFont normal = laps_->font(), bold = laps_->font();
        bold.setBold(true);
        const QFontMetrics fmNormal(normal), fmBold(bold);
        QFont headerFont = laps_->header()->font();
        headerFont.setPointSizeF(8.0);
        headerFont.setBold(true);
        const QFontMetrics fmHeader(headerFont);
        constexpr int kCellPadding = 20;  // 2 x 6 px item padding (light.qss), the grid line and some air
        for (int c = 0; c < lapModel_->columnCount(); c++) {
            // FastRoute: the header text fits too (QuickRoute sized to the cells only).
            int w = std::max(20, fmHeader.horizontalAdvance(lapModel_->headerData(c, Qt::Horizontal, Qt::DisplayRole).toString()) + kCellPadding);
            for (int r = 0; r < lapModel_->rowCount(); r++)
                w = std::max(w, (r == lapModel_->rowCount() - 1 ? fmBold : fmNormal).horizontalAdvance(lapModel_->cellText(r, c)) + kCellPadding);
            if (c == 0) w += laps_->indentation();  // room for the expand arrow
            laps_->setColumnWidth(c, w);
        }
        // FastRoute: only the basic columns unless the user expands the split times.
        static const QStringList basicColumns = {"LapNumber", "ElapsedTime", "ElapsedTimeFromStart", "Time", "RouteDistance",
                                                 "AverageRoutePace"};
        const bool all = applicationSettings_->allLapColumnsVisible();
        // Columns follow the selected lap property types, in order.
        QStringList columnTypes;
        for (const auto& t : applicationSettings_->lapPropertyTypes())
            if (t.selected) columnTypes << t.routePropertyType;
        for (int c = 0; c < lapModel_->columnCount(); c++) {
            const bool basic = c < columnTypes.size() && basicColumns.contains(columnTypes[c]);
            laps_->setColumnHidden(c, !all && !basic);
        }
    }
    spanLapDetailRows();
    if (lapModel_->rowCount() > 0) selectLapRow(lapModel_->rowCount() - 1);
    int width = 0;
    for (int c = 0; c < lapModel_->columnCount(); c++)
        if (!laps_->isColumnHidden(c)) width += laps_->columnWidth(c);
    updatingUINowCounter_++;
    // rightPanel.Width = sum of column widths + laps.Margin.Horizontal
    const int rightWidth = width + 10 + 4 + (laps_->verticalScrollBar() ? laps_->style()->pixelMetric(QStyle::PM_ScrollBarExtent) : 0);
    QList<int> sizes = horizontalSplitter_->sizes();
    if (sizes.size() == 2) {
        const int total2 = sizes[0] + sizes[1];
        sizes[1] = std::max(std::min(rightWidth, std::max(100, total2 / 2)), rightPanel_->minimumSizeHint().width());  // FastRoute: keep at least half of the width for the map
        sizes[0] = total2 - sizes[1];
        horizontalSplitter_->setSizes(sizes);
    }
    updatingUINowCounter_--;
}

void MainWindow::setLapGridHeaders() {
    if (lapInfoList_.empty()) return;
    const auto props = lapInfoList_[0]->getProperties();
    for (int i = 0; i < static_cast<int>(props.size()); i++) {
        if (!props[static_cast<size_t>(i)]) continue;
        const rp::RoutePropertyTypeInfo* info = rp::RoutePropertyTypes::find(props[static_cast<size_t>(i)]->typeName());
        if (info && info->displayNameFn) lapModel_->setHeader(i, info->displayName());
    }
}

void MainWindow::sortLapGrid() {
    if (lapInfoList_.size() <= 1) return;
    int selectedIndex = -1;
    const int row = selectedLapRow();
    if (row >= 0 && row < static_cast<int>(lapInfoList_.size())) selectedIndex = lapInfoList_[static_cast<size_t>(row)]->index();
    const int column = lapSortOrderColumnIndex_;
    std::stable_sort(lapInfoList_.begin(), lapInfoList_.end(), [column](const LapInfoPtr& a, const LapInfoPtr& b) {
        if (a->index() == -1) return false;
        if (b->index() == -1) return true;
        return a->compareProperty(*b, column) < 0;
    });
    if (lapSortOrder_ == SortOrder::Descending) std::reverse(lapInfoList_.begin(), lapInfoList_.end() - 1);
    for (int i = 0; i < static_cast<int>(lapInfoList_.size()); i++) {
        if (lapInfoList_[static_cast<size_t>(i)]->index() == selectedIndex) {
            selectLapRow(i);
            break;
        }
    }
}

void MainWindow::lapsHeaderClicked(int column) {
    lapSortOrder_ = (column != lapSortOrderColumnIndex_ || lapSortOrder_ != SortOrder::Ascending) ? SortOrder::Ascending : SortOrder::Descending;
    lapSortOrderColumnIndex_ = column;
    sortLapGrid();
    lapModel_->refresh();
}

void MainWindow::lapsSelectionChanged() {
    if (updatingUINow()) return;
    beginWork();
    createLapHistogram();
    drawLapHistogram();
    createLineGraph();
    drawLineGraph();
    alphaAdjustSelectedLap();
    endWork();
}

QString MainWindow::getLapsInfoAsText() const {
    QString s;
    for (int r = 0; r < lapModel_->rowCount(); r++) {
        for (int c = 0; c < lapModel_->columnCount(); c++) s += lapModel_->cellText(r, c) + "\t";
        s += "\n";
    }
    return s;
}

void MainWindow::lapsContextMenu(const QPoint& pos) {
    QMenu menu(this);
    menu.addAction(Strings::SelectLapInfoColumns(), this, &MainWindow::selectLapInfoColumns);
    menu.addAction(Strings::CopyToClipboard(), this, [this] { QApplication::clipboard()->setText(getLapsInfoAsText()); });
    menu.addAction(Strings::Print(), this, [this] {
        // The printer works on a table: print the lap rows with the visible columns.
        QTableView table;
        table.setModel(lapModel_);
        table.setFont(laps_->font());
        table.verticalHeader()->setVisible(false);
        for (int c = 0; c < lapModel_->columnCount(); c++) {
            table.setColumnHidden(c, laps_->isColumnHidden(c));
            table.setColumnWidth(c, laps_->columnWidth(c));
        }
        LapGridViewPrinter printer(&table);
        printer.print(canvas_->document() ? canvas_->document()->fileName() : QString());
    });
    QModelIndex at = laps_->indexAt(pos);
    if (at.parent().isValid()) at = at.parent();  // a detail line belongs to its lap
    const int row = at.isValid() ? at.row() : -1;
    if (row > -1 && row < lapModel_->rowCount() - 1) {
        lapIndexToDelete_ = lapInfoList_[static_cast<size_t>(row)]->index();
        menu.addAction(fr::format(Strings::DeleteLapX(), lapIndexToDelete_), this,
                       [this] { canvas_->deleteLap((*canvas_->currentSession()->laps())[lapIndexToDelete_]); });
    }
    menu.exec(laps_->viewport()->mapToGlobal(pos));
}

void MainWindow::selectLapInfoColumns() {
    SelectableRoutePropertyTypeNameCollection types = applicationSettings_->lapPropertyTypes();
    if (!types.empty()) types.erase(types.begin());
    SelectRoutePropertyTypesForm form(types, this);
    form.setWindowTitle(Strings::SelectLapInfoColumns());
    if (form.exec() == QDialog::Accepted) {
        SelectableRoutePropertyTypeNameCollection newTypes{{"LapNumber", true}};
        for (const auto& t : form.routePropertyTypes()) newTypes.push_back(t);
        applicationSettings_->setLapPropertyTypes(newTypes);
        calculateLapInfo();
    }
}

// -----------------------------------------------------------------------------------------------
// Color range

std::optional<double> MainWindow::parseColorRangeValue(const QString& text) const {
    return getNumericConverterFromWaypointAttribute(selectedColorCodingAttribute())->toNumeric(text);
}

QString MainWindow::formatColorRangeValue(std::optional<double> value) const {
    return getNumericConverterFromWaypointAttribute(selectedColorCodingAttribute())->toString(value);
}

void MainWindow::showGradientEditor() {
    if (!canvas_->currentSession()) return;
    GradientEditor editor(this);
    const QString path = gradientsFolder();
    std::vector<GradientPtr> list;
    const auto addUnique = [&list](const GradientPtr& g) {
        if (!g) return;
        for (const auto& x : list)
            if (x->equals(*g)) return;
        list.push_back(g);
    };
    for (const auto& [a, rls] : SessionSettings::createDefaultRouteLineSettingsCollection()) addUnique(rls->colorRange()->gradient());
    for (const auto& [a, rls] : canvas_->currentSession()->settings()->routeLineSettingsCollection()) addUnique(rls->colorRange()->gradient());
    for (const auto& g : getGradientsInFolder(path)) addUnique(g);
    editor.setGradients(list);
    editor.setCurrentGradient(colorRangeIntervalSlider_->colorRange() ? colorRangeIntervalSlider_->colorRange()->gradient() : nullptr);
    if (editor.exec() == QDialog::Accepted) {
        QDir dir(path);
        if (dir.exists())
            for (const QString& f : dir.entryList(QDir::Files)) dir.remove(f);
        saveGradientsToFolder(editor.gradients(), path);
        if (editor.currentGradient()) {
            beginWork();
            const auto& rls = canvas_->currentSession()->settings()->routeLineSettingsCollection().at(selectedColorCodingAttribute());
            rls->colorRange()->setGradient(editor.currentGradient());
            // FastRoute: the adjust-route line keeps its own color (the original took the gradient's end color).
            updateUI();
            canvas_->drawMap(Canvas::Route | Canvas::Markers);
            createLapHistogram();
            drawLapHistogram();
            createLineGraph();
            drawLineGraph();
            endWork();
        }
    }
}

void MainWindow::updateColorRangeInterval(WaypointAttribute attribute, double minValue, double maxValue, bool setSlidersToMinAndMax) {
    if (attribute == WaypointAttribute::Pace && minValue > 1800.0) minValue = 1800.0;
    if (attribute == WaypointAttribute::Pace && maxValue > 1800.0) maxValue = 1800.0;
    const auto& crs = canvas_->document()->settings()->colorRangeIntervalSliderSettings().at(attribute);
    const auto& rls = canvas_->currentSession()->settings()->routeLineSettingsCollection().at(attribute);
    updatingUINowCounter_++;
    crs->setMinValue(minValue);
    crs->setMaxValue(maxValue);
    const ColorRangePtr& cr = rls->colorRange();
    if (setSlidersToMinAndMax) {
        cr->setStartValue(crs->minValue());
        cr->setEndValue(crs->maxValue());
    } else {
        if (cr->startValue() < crs->minValue()) cr->setStartValue(crs->minValue());
        if (cr->startValue() > crs->maxValue()) cr->setStartValue(crs->maxValue());
        if (cr->endValue() < crs->minValue()) cr->setEndValue(crs->minValue());
        if (cr->endValue() > crs->maxValue()) cr->setEndValue(crs->maxValue());
    }
    updatingUINowCounter_--;
}

void MainWindow::performColorRangeIntervalAutoAdjustment() {
    if (!canvas_->currentSession()) return;
    const WaypointAttribute attribute = selectedColorCodingAttribute();
    auto list = canvas_->currentSession()->route()->getOrderedValues(attribute, getAutoAdjustColorRangeIntervalPercentages(attribute), TimeSpan(0, 0, 1));
    if (list.size() > 1 && list[0] && list[1]) {
        const double d = *list[1] - *list[0];
        list[0] = *list[0] - 0.1 * d;
        list[1] = *list[1] + 0.1 * d;
        if (attribute == WaypointAttribute::Pace) list[1] = std::min(1800.0, *list[1]);
        if (attribute == WaypointAttribute::DirectionDeviationToNextLap) list[0] = 0.0;
        if (attribute == WaypointAttribute::MapReadingDuration) list[0] = 0.0;
        beginWork();
        updateColorRangeInterval(attribute, *list[0], *list[1], true);
        performFullRedraw();
        endWork();
    }
}

void MainWindow::performFullRedraw() {
    if (openingDocumentNow_) return;
    updateUI();
    canvas_->drawMap(Canvas::Route | Canvas::Markers);
    createLapHistogram();
    drawLapHistogram();
    createLineGraph();
    drawLineGraph();
}

void MainWindow::colorRangeIntervalButtonClick() {
    if (!canvas_->document()) return;
    const auto& crs = canvas_->document()->settings()->colorRangeIntervalSliderSettings().at(selectedColorCodingAttribute());
    ColorRangeIntervalEditor editor(getNumericConverterFromWaypointAttribute(selectedColorCodingAttribute()), crs->minValue(), crs->maxValue(), this);
    if (editor.exec() == QDialog::Accepted) {
        beginWork();
        updateColorRangeInterval(selectedColorCodingAttribute(), editor.intervalStart(), editor.intervalEnd(), false);
        performFullRedraw();
        endWork();
    }
}

void MainWindow::colorRangeIntervalSliderEndValueChanged() {
    if (updatingUINow()) return;
    beginWork();
    colorRangeIntervalSliderEndValueChanging();
    canvas_->drawMap(Canvas::Route | Canvas::Markers);
    createLapHistogram();
    drawLapHistogram();
    createLineGraph();
    drawLineGraph();
    endWork();
}

void MainWindow::colorRangeIntervalSliderStartValueChanged() {
    if (updatingUINow()) return;
    beginWork();
    colorRangeIntervalSliderStartValueChanging();
    canvas_->drawMap(Canvas::Route | Canvas::Markers);
    createLapHistogram();
    drawLapHistogram();
    createLineGraph();
    drawLineGraph();
    endWork();
}

void MainWindow::colorRangeIntervalSliderEndValueChanging() {
    if (updatingUINow() || !colorRangeIntervalSlider_->colorRange() || !canvas_->currentSession()) return;
    updatingUINowCounter_++;
    const double endValue = colorRangeIntervalSlider_->colorRange()->endValue();
    colorRangeEndValue_->setText(formatColorRangeValue(endValue));
    currentRouteLineSettings()->colorRange()->setEndValue(endValue);
    colorRangeEndValue_->selectAll();
    updatingUINowCounter_--;
}

void MainWindow::colorRangeIntervalSliderStartValueChanging() {
    if (updatingUINow() || !colorRangeIntervalSlider_->colorRange() || !canvas_->currentSession()) return;
    updatingUINowCounter_++;
    const double startValue = colorRangeIntervalSlider_->colorRange()->startValue();
    colorRangeStartValue_->setText(formatColorRangeValue(startValue));
    currentRouteLineSettings()->colorRange()->setStartValue(startValue);
    colorRangeStartValue_->selectAll();
    updatingUINowCounter_--;
}

void MainWindow::colorRangeStartValueLeave() {
    if (!canvas_->currentSession()) return;
    const std::optional<double> v = parseColorRangeValue(colorRangeStartValue_->text());
    const RouteLineSettingsPtr rls = currentRouteLineSettings();
    if (v) {
        if (*v < colorRangeIntervalSlider_->minValue()) {
            colorRangeIntervalSlider_->setMinValue(*v);
            updateColorRangeInterval(selectedColorCodingAttribute(), colorRangeIntervalSlider_->minValue(), colorRangeIntervalSlider_->maxValue(), false);
            updateUI();
        }
        rls->colorRange()->setStartValue(std::max(std::min(*v, colorRangeIntervalSlider_->maxValue()), colorRangeIntervalSlider_->minValue()));
    }
    colorRangeStartValue_->setText(formatColorRangeValue(rls->colorRange()->startValue()));
    if (colorRangeIntervalSlider_->colorRange()) colorRangeIntervalSlider_->colorRange()->setStartValue(rls->colorRange()->startValue());
}

void MainWindow::colorRangeEndValueLeave() {
    if (!canvas_->currentSession()) return;
    const std::optional<double> v = parseColorRangeValue(colorRangeEndValue_->text());
    const RouteLineSettingsPtr rls = currentRouteLineSettings();
    if (v) {
        if (*v > colorRangeIntervalSlider_->maxValue()) {
            colorRangeIntervalSlider_->setMaxValue(*v);
            updateColorRangeInterval(selectedColorCodingAttribute(), colorRangeIntervalSlider_->minValue(), colorRangeIntervalSlider_->maxValue(), false);
            updateUI();
        }
        rls->colorRange()->setEndValue(std::max(std::min(*v, colorRangeIntervalSlider_->maxValue()), colorRangeIntervalSlider_->minValue()));
    }
    colorRangeEndValue_->setText(formatColorRangeValue(rls->colorRange()->endValue()));
    if (colorRangeIntervalSlider_->colorRange()) colorRangeIntervalSlider_->colorRange()->setEndValue(rls->colorRange()->endValue());
}

void MainWindow::colorCodingAttributesChanged() {
    beginWork();
    canvas_->setPreventRedraw(true);
    canvas_->setColorCodingAttribute(selectedColorCodingAttribute());
    canvas_->setSecondaryColorCodingAttribute(selectedSecondaryColorCodingAttribute());
    canvas_->setPreventRedraw(false);
    if (!updatingUINow()) updateUI();
    createLapHistogram();
    drawLapHistogram();
    createLineGraph();
    drawLineGraph();
    canvas_->drawMap(Canvas::Route | Canvas::Markers);
    endWork();
}

void MainWindow::routeLineMaskVisibleChanged() {
    if (!canvas_->currentSession()) return;
    currentRouteLineSettings()->setMaskVisible(routeLineMaskVisible_->isChecked());
    if (!updatingUINow()) canvas_->drawMap(Canvas::Route | Canvas::Markers);
}

void MainWindow::gradientAlphaAdjustmentValueChanged() {
    if (updatingUINow() || !canvas_->currentSession()) return;
    const RouteLineSettingsPtr rls = currentRouteLineSettings();
    rls->setAlphaAdjustment(gradientAlphaAdjustment_->value() / 10.0);
    colorRangeIntervalSlider_->setAlphaAdjustment(rls->alphaAdjustment());
    colorRangeIntervalSlider_->update();
    if (!gradientAlphaAdjustment_->isSliderDown()) gradientAlphaAdjustmentReleased();  // keyboard / wheel / click changes
}

void MainWindow::gradientAlphaAdjustmentReleased() {
    if (updatingUINow() || !canvas_->currentSession()) return;
    const RouteLineSettingsPtr rls = currentRouteLineSettings();
    LapPtr lap;
    const int row = selectedLapRow();
    if (row >= 0 && row < lapModel_->rowCount() - 1) lap = (*canvas_->currentSession()->laps())[lapInfoList_[static_cast<size_t>(row)]->index()];
    canvas_->alphaAdjustLap(canvas_->currentSession(), lap, GraphicsUtil::combineAlphaAdjustments(rls->alphaAdjustment(), 0.5),
                            GraphicsUtil::combineAlphaAdjustments(rls->alphaAdjustment(), -0.5), rls->alphaAdjustment());
    canvas_->drawMap(Canvas::Route | Canvas::Markers);
}

void MainWindow::routeLineMaskColorButtonClick() {
    if (!canvas_->currentSession()) return;
    ColorChooser chooser(this);
    const RouteLineSettingsPtr rls = currentRouteLineSettings();
    const bool adjust = canvas_->currentMouseTool() == Canvas::MouseTool::AdjustRoute;
    chooser.setColor(adjust ? rls->monochromeColor() : rls->maskColor());
    if (chooser.exec() == QDialog::Accepted) {
        if (adjust)
            rls->setMonochromeColor(chooser.color());
        else
            rls->setMaskColor(chooser.color());
        updateUI();
        canvas_->drawMap(Canvas::Route | Canvas::Markers);
    }
}

void MainWindow::routeLineMaskWidthChanged() {
    if (updatingUINow() || !canvas_->currentSession()) return;
    currentRouteLineSettings()->setMaskWidth(routeLineMaskWidth_->value());
    canvas_->drawMap(Canvas::Route | Canvas::Markers);
}

void MainWindow::routeLineWidthChanged() {
    if (updatingUINow() || !canvas_->currentSession()) return;
    if (canvas_->currentMouseTool() == Canvas::MouseTool::AdjustRoute)
        currentRouteLineSettings()->setMonochromeWidth(routeLineWidth_->value());
    else
        currentRouteLineSettings()->setWidth(routeLineWidth_->value());
    canvas_->drawMap(Canvas::Route | Canvas::Markers);
}

// -----------------------------------------------------------------------------------------------
// Zoom / hover / momentaneous info

void MainWindow::updateZoom() {
    if (startingUpNow_ || updatingZoomNow_) return;
    updatingZoomNow_ = true;
    QString s = toolStripZoom_->currentText();
    s.remove('%');
    bool ok = false;
    double zoom = QLocale().toDouble(s.trimmed(), &ok);
    if (!ok) zoom = s.trimmed().toDouble(&ok);
    zoom = ok ? zoom / 100.0 : 1.0;
    canvas_->setZoom(zoom);
    toolStripZoom_->setCurrentText(QString("%1 %").arg(std::lround(canvas_->zoom() * 100.0)));
    updatingZoomNow_ = false;
}

void MainWindow::canvasBeforeZoomChanged() {
    beginWork();
    updateUI();
}

void MainWindow::canvasAfterZoomChanged() {
    updateUI();
    toolStripZoom_->lineEdit()->selectAll();
    endWork();
}

void MainWindow::canvasDocumentChanged() {
    updateUI();
    documentChanged_ = true;
}

void MainWindow::canvasRouteMouseHover(const ParameterizedLocation& pl, bool isClose) {
    handleMouseHover(pl, isClose);
    if (isClose && lineGraph_->graph() && canvas_->currentSession()) {
        const RoutePtr& route = canvas_->currentSession()->route();
        double value = 0.0;
        switch (lineGraph_->graph()->xAxisAttribute()) {
            case DomainAttribute::TimeOfDay:
                value = static_cast<double>(route->getTimeFromParameterizedLocation(pl).toLocalTime().ticks()) / 10000000.0;
                break;
            case DomainAttribute::ElapsedTime:
                value = static_cast<double>(route->getTimeFromParameterizedLocation(pl).ticks() - route->firstWaypoint()->time().ticks()) / 10000000.0;
                break;
            case DomainAttribute::Distance:
                value = route->getAttributeFromParameterizedLocation(WaypointAttribute::Distance, pl).value_or(0.0);
                break;
        }
        lineGraph_->setHoverXValue(value);
    } else {
        lineGraph_->setHoverXValue(std::nullopt);
    }
}

void MainWindow::handleMouseHover(const OptPL& pl, bool showMarker) {
    if (showMarker && pl)
        updateMomentaneousInfo(pl);
    else
        resetMomentaneousInfo();
}

void MainWindow::resetMomentaneousInfo() { updateMomentaneousInfo(std::nullopt); }

void MainWindow::calculateMomentaneousInfoLabelRectangles() {
    momentaneousInfoLabelRectangles_.clear();
    if (!canvas_->document() || !canvas_->currentSession()) return;
    const SessionPtr session = canvas_->currentSession();
    const RoutePtr& route = session->route();
    int row = 0;
    const QMargins pad = momentaneousInfoPanel_->contentsMargins();
    const QFontMetrics fmName(momentaneousInfoPanel_->font()), fmValue(momentaneousInfoPanel_->valueFont());
    const auto retriever = ExternalRoutePropertyRetriever(session->settings()).delegate();
    const int padH = MomentaneousInfoPanel::padL + MomentaneousInfoPanel::padR;
    const int padV = MomentaneousInfoPanel::padT + MomentaneousInfoPanel::padB;
    const int textHeight = std::max(fmName.height(), fmValue.height());
    const int rowHeight = textHeight + padV;
    const int available = std::max(momentaneousInfoPanel_->width(), width()) - pad.right();
    int x = pad.left();
    for (const auto& type : applicationSettings_->momentaneousInfoPropertyTypes()) {
        if (!type.selected) continue;
        rp::RoutePropertyPtr property;
        try {
            property = rp::RoutePropertyTypes::create(type.routePropertyType, session, rp::RouteLocations(OptPL(route->firstPL())), retriever);
        } catch (const std::exception&) {
            continue;
        }
        if (!property || !property->containsValue()) continue;
        QString fmt = routePropertyNameAndValueFormat(property->typeName());
        if (fmt.isEmpty()) fmt = property->typeName() + ": {0}";
        const InfoChipText text = splitNameAndValue(fmt, property->maxWidthString());
        int textWidth = fmValue.horizontalAdvance(text.value);
        if (!text.name.isEmpty()) textWidth += fmName.horizontalAdvance(text.name) + MomentaneousInfoPanel::nameValueGap;
        if (x > pad.left() && x + textWidth + padH > available) {
            row++;
            x = pad.left();
        }
        const QRect r(QPoint(x + MomentaneousInfoPanel::padL, pad.top() + row * rowHeight + MomentaneousInfoPanel::padT),
                      QSize(textWidth, textHeight));
        x += textWidth + padH + MomentaneousInfoPanel::gap;
        momentaneousInfoLabelRectangles_.emplace_back(type.routePropertyType, r);
    }
    momentaneousInfoPanel_->setVisible(true);
    momentaneousInfoPanel_->setDesiredHeight((row + 1) * rowHeight + pad.top() + pad.bottom());
    updateMomentaneousInfo(std::nullopt);
}

void MainWindow::updateMomentaneousInfo(const OptPL& pl) {
    momentaneousInfoPanel_->pl = pl;
    momentaneousInfoPanel_->repaint();
}

void MainWindow::momentaneousInfoContextMenu(const QPoint& pos) {
    QMenu menu(this);
    menu.addAction(Strings::SelectMomentaneousInfoProperties(), this, &MainWindow::selectMomentaneousInfoProperties);
    menu.exec(momentaneousInfoPanel_->mapToGlobal(pos));
}

void MainWindow::selectMomentaneousInfoProperties() {
    SelectRoutePropertyTypesForm form(applicationSettings_->momentaneousInfoPropertyTypes(), this);
    form.setWindowTitle(Strings::SelectMomentaneousInfoProperties());
    if (form.exec() == QDialog::Accepted) {
        applicationSettings_->setMomentaneousInfoPropertyTypes(form.routePropertyTypes());
        calculateMomentaneousInfoLabelRectangles();
    }
}

void MainWindow::alphaAdjustSelectedLap() {
    const int row = selectedLapRow();
    if (row < 0 || !canvas_->currentSession()) return;
    const SessionPtr session = canvas_->currentSession();
    LapPtr lap;
    if (row < lapModel_->rowCount() - 1) lap = (*session->laps())[lapInfoList_[static_cast<size_t>(row)]->index()];
    const RouteLineSettingsPtr rls = currentRouteLineSettings();
    canvas_->alphaAdjustLap(session, lap, GraphicsUtil::combineAlphaAdjustments(rls->alphaAdjustment(), 0.5),
                            GraphicsUtil::combineAlphaAdjustments(rls->alphaAdjustment(), -0.5), rls->alphaAdjustment());
    if (lap) {
        const LapPtr& previous = (*session->laps())[lapInfoList_[static_cast<size_t>(row)]->index() - 1];
        const auto rect = session->adjustedRoute()->getBoundingRectangle(session->route()->getParameterizedLocationFromTime(previous->time()),
                                                                         session->route()->getParameterizedLocationFromTime(lap->time()));
        if (rect) canvas_->ensureLegIsVisible(*rect, true);
    }
}

// -----------------------------------------------------------------------------------------------
// Lap histogram / line graph

void MainWindow::createLapHistogram() {
    const int row = selectedLapRow();
    if (row < 0 || !canvas_->currentSession()) {
        lapHistogram_.reset();
        return;
    }
    lapHistogram_ = std::make_shared<ColorfulHistogram>();
    const SessionPtr session = canvas_->currentSession();
    const LapInfoPtr& lapInfo = lapInfoList_[static_cast<size_t>(row)];
    DateTime t0, t1;
    if (lapInfo->index() == -1) {
        t0 = session->route()->firstWaypoint()->time();
        t1 = session->route()->lastWaypoint()->time();
    } else {
        t0 = (*session->laps())[lapInfo->index() - 1]->time();
        t1 = (*session->laps())[lapInfo->index()]->time();
    }
    const RoutePtr& route = session->route();
    const WaypointAttribute attribute = selectedColorCodingAttribute();
    const OptPL pl0 = route->getParameterizedLocationFromTime(t0);
    const OptPL pl1 = route->getParameterizedLocationFromTime(t1);
    lapHistogram_->histogramData().clear();
    if (pl0 && pl1)
        for (const auto& v : route->getMomentaneousValueList(attribute, *pl0, *pl1, TimeSpan(0, 0, 1)))
            if (v) lapHistogram_->histogramData().push_back(*v);
    const auto& rls = session->settings()->routeLineSettingsCollection().at(attribute);
    const auto& crs = canvas_->document()->settings()->colorRangeIntervalSliderSettings().at(attribute);
    lapHistogram_->setStartValue(crs->minValue());
    lapHistogram_->setEndValue(crs->maxValue());
    lapHistogram_->setBinWidth(canvas_->document()->settings()->lapHistogramSettings().at(attribute)->binWidth());
    lapHistogram_->setColorRange(rls->colorRange());
    lapHistogram_->setXAxisCaption(WaypointAttributeString(attribute).name() + " (" + WaypointAttributeString(attribute).unit() + ")");
    lapHistogram_->setIncludeOutOfRangeValues(true);
    lapHistogram_->setXAxisNumericConverter(getNumericConverterFromWaypointAttribute(attribute));
    lapHistogram_->setXAxisScaleCreator(createScaleCreatorLikeSlider(lapHistogram_->startValue(), lapHistogram_->endValue(), 10));
}

void MainWindow::validateAndFormatLapHistogramBinWidthValue() {
    if (!canvas_->document()) return;
    beginWork();
    const std::optional<double> v = parseColorRangeValue(lapHistogramBinWidth_->text());
    const auto& s = canvas_->document()->settings()->lapHistogramSettings().at(selectedColorCodingAttribute());
    if (v) s->setBinWidth(*v);
    lapHistogramBinWidth_->setText(formatColorRangeValue(s->binWidth()));
    createLapHistogram();
    drawLapHistogram();
    endWork();
}

void MainWindow::drawLapHistogram() { lapHistogramPanel_->update(); }

void MainWindow::exportLapHistogramImage() {
    if (!lapHistogram_) return;
    int filterIndex = 1;
    const QString filter = Strings::FileFilter_JpegFiles() + "|" + Strings::FileFilter_PngFiles() + "|" + Strings::FileFilter_TiffFiles();
    const QString dir = initialFolder(static_cast<int>(ApplicationSettings::FileDialogType::ExportImage));
    const QString name = fileNameProposalBase() + ", " + Strings::Histogram();
    const QString fileName = showFileDialog(true, Strings::ExportImageTitle(), filter, dir, dir.isEmpty() ? name : QDir(dir).filePath(name), &filterIndex);
    if (fileName.isEmpty()) return;
    beginWork();
    try {
        const char* format = filterIndex == 2 ? "PNG" : filterIndex == 3 ? "TIFF" : "JPEG";
        const QMargins m = lapHistogramPanel_->contentsMargins();
        QImage image(lapHistogramPanel_->width() - m.left() - m.right(), lapHistogramPanel_->height() - m.top() - m.bottom(), QImage::Format_ARGB32);
        image.fill(Qt::white);
        QPainter g(&image);
        lapHistogram_->draw(g, QRectF(0, 0, image.width(), image.height()));
        g.end();
        if (!image.save(fileName, format)) throw Exception(fileName);
        setInitialFolder(static_cast<int>(ApplicationSettings::FileDialogType::ExportImage), fileName);
    } catch (const std::exception& e) {
        showExceptionMessageBox(e, Strings::Error_ExportImage());
    }
    endWork();
}

void MainWindow::createLineGraph() {
    if (!canvas_->document() || !lineGraph_->graph()) return;
    const int row = selectedLapRow();
    if (row < 0) return;
    const SessionPtr session = canvas_->currentSession();
    const WaypointAttribute attribute = selectedColorCodingAttribute();
    const auto& crs = canvas_->document()->settings()->colorRangeIntervalSliderSettings().at(attribute);
    const LineGraphPtr& graph = lineGraph_->graph();
    graph->setYAxisAttribute(attribute);
    graph->setSession(session);
    graph->setYAxisMinValue(crs->minValue());
    graph->setYAxisMaxValue(crs->maxValue());
    graph->setYAxisScaleCreator(createScaleCreatorLikeSlider(crs->minValue(), crs->maxValue(), 10));
    graph->setYAxisNumericConverter(getNumericConverterFromWaypointAttribute(attribute));
    graph->setXAxisAttribute(DomainAttribute::TimeOfDay);
    const LapInfoPtr& lapInfo = lapInfoList_[static_cast<size_t>(row)];
    const RoutePtr& route = session->route();
    if (lapInfo->index() == -1) {
        graph->setStartPL(route->getParameterizedLocationFromTime(route->firstWaypoint()->time()).value_or(route->firstPL()));
        graph->setEndPL(route->getParameterizedLocationFromTime(route->lastWaypoint()->time()).value_or(route->firstPL()));
    } else {
        graph->setStartPL(route->getParameterizedLocationFromTime((*session->laps())[lapInfo->index() - 1]->time()).value_or(route->firstPL()));
        graph->setEndPL(route->getParameterizedLocationFromTime((*session->laps())[lapInfo->index()]->time()).value_or(route->firstPL()));
    }
    switch (attribute) {
        case WaypointAttribute::Pace: graph->setYAxisCaption(Strings::Pace() + " (" + Strings::Unit_Pace() + ")"); break;
        case WaypointAttribute::Speed: graph->setYAxisCaption(Strings::Speed() + " (" + Strings::Unit_Speed() + ")"); break;
        case WaypointAttribute::HeartRate: graph->setYAxisCaption(Strings::HeartRate() + " (" + Strings::Unit_HeartRate() + ")"); break;
        case WaypointAttribute::Altitude: graph->setYAxisCaption(Strings::Altitude() + " (" + Strings::Unit_Altitude() + ")"); break;
        case WaypointAttribute::DirectionDeviationToNextLap:
            graph->setYAxisCaption(Strings::Direction() + " (" + Strings::Unit_Direction() + ")");
            break;
        case WaypointAttribute::MapReadingDuration: graph->setYAxisCaption(Strings::MapReadingDuration()); break;
        default: break;
    }
    switch (graph->xAxisAttribute()) {
        case DomainAttribute::TimeOfDay: graph->setXAxisCaption(Strings::Time()); break;
        case DomainAttribute::ElapsedTime: graph->setXAxisCaption(Strings::ElapsedTime()); break;
        case DomainAttribute::Distance: graph->setXAxisCaption(Strings::Distance() + " (" + Strings::Unit_Distance() + ")"); break;
    }
    graph->calculate();
    lineGraph_->create();
}

void MainWindow::drawLineGraph() { lineGraph_->draw(); }

void MainWindow::validateAndFormatSmoothingIntervalLengthValue() {
    if (!canvas_->document()) return;
    beginWork();
    const numeric::TimeConverter tc(numeric::TimeConverter::TimeConverterType::ElapsedTime);
    const std::optional<double> v = tc.toNumeric(smoothingIntervalLength_->text());
    const WaypointAttribute attribute = selectedColorCodingAttribute();
    auto& intervals = canvas_->document()->settings()->defaultSessionSettings()->smoothingIntervals();
    if (v) {
        intervals[attribute] = Interval(-*v / 2.0, *v / 2.0);
        if (attribute == WaypointAttribute::Speed) intervals[WaypointAttribute::Pace] = intervals[attribute];
        if (attribute == WaypointAttribute::Pace) intervals[WaypointAttribute::Speed] = intervals[attribute];
        for (const auto& session : *canvas_->document()->sessions()) session->route()->setSmoothingIntervals(intervals);
        canvas_->drawMap(Canvas::Route | Canvas::Markers);
        calculateLapInfo();
        createLapHistogram();
        drawLapHistogram();
        createLineGraph();
        drawLineGraph();
    }
    smoothingIntervalLength_->setText(tc.toString(intervals.at(attribute).length()));
    endWork();
}

void MainWindow::validateAndFormatCircleTimeRadiusValue() {
    if (!canvas_->document()) return;
    beginWork();
    bool ok = false;
    const double r = QLocale().toDouble(circleTimeRadius_->text(), &ok);
    if (ok) {
        canvas_->document()->settings()->defaultSessionSettings()->setCircleTimeRadius(r);
        calculateLapInfo();
        createLapHistogram();
        drawLapHistogram();
        createLineGraph();
        drawLineGraph();
    }
    circleTimeRadius_->setText(QString::number(canvas_->document()->settings()->defaultSessionSettings()->circleTimeRadius()));
    endWork();
}

void MainWindow::lineGraphMouseHover(const OptPL& pl, bool isClose) {
    canvas_->drawActiveHandle(pl);
    handleMouseHover(pl, isClose && pl.has_value());
}

void MainWindow::lineGraphMouseDown(const OptPL& pl, bool /*isClose*/) {
    if (!pl) return;
    switch (canvas_->currentMouseTool()) {
        case Canvas::MouseTool::Lap:
            canvas_->addLap(*pl, (QApplication::keyboardModifiers() & Qt::ShiftModifier) != 0);
            break;
        case Canvas::MouseTool::Cut:
            canvas_->cut(*pl);
            break;
        default:
            break;
    }
}

// -----------------------------------------------------------------------------------------------
// Sessions

void MainWindow::sessionsCurrentRowChanged(int row) {
    if (updatingUINow() || row < 0 || !canvas_->document()) return;
    canvas_->setCurrentSession((*canvas_->document()->sessions())[row]);
    canvas_->drawMap(Canvas::Route | Canvas::Markers);
}

void MainWindow::sessionsItemChanged(QListWidgetItem* item) {
    if (updatingUINow() || !canvas_->document()) return;
    const int index = sessions_->row(item);
    const SessionPtr& session = (*canvas_->document()->sessions())[index];
    if (item->checkState() == Qt::Unchecked)
        canvas_->selectedSessions().remove(session);
    else if (!canvas_->selectedSessions().contains(session))
        canvas_->selectedSessions().add(session);
    canvas_->drawMap(Canvas::Route | Canvas::Markers);
}

void MainWindow::canvasCurrentSessionChanged() {
    if (openingDocumentNow_) return;
    updateUI();
    calculateLapInfo();
    alphaAdjustSelectedLap();
    calculateMomentaneousInfoLabelRectangles();
    createLapHistogram();
    drawLapHistogram();
    createLineGraph();
    drawLineGraph();
}

// -----------------------------------------------------------------------------------------------
// Recent documents, panels, misc

void MainWindow::updateRecentDocumentsListInMenu() {
    for (QAction* a : recentDocumentActions_) {
        menuFile_->removeAction(a);
        recentDocumentsMenu_->removeAction(a);
        a->deleteLater();
    }
    recentDocumentActions_.clear();
    const auto& names = applicationSettings_->recentDocumentFileNames();
    menuFileRecentDocumentsSeparator_->setVisible(!names.empty());
    int n = 0;
    for (const QString& item : names) {
        n++;
        const QString prefix = n == 10 ? "1&0" : "&" + QString::number(n);
        auto* a = new QAction(prefix + " " + pathShortener(item, 50).replace("&", "&&"), this);
        connect(a, &QAction::triggered, this, [this, item] { openDocumentWithFileName(item, true); });
        menuFile_->insertAction(menuFileSeparator1_, a);
        recentDocumentsMenu_->addAction(a);
        recentDocumentActions_.push_back(a);
    }
}

void MainWindow::toggleRightPanel(bool visible) {
    if (updatingUINow()) return;
    applicationSettings_->setRightPanelVisible(visible);
    updateUI();
}

void MainWindow::toggleBottomPanel(bool visible) {
    if (updatingUINow()) return;
    applicationSettings_->setBottomPanelVisible(visible);
    updateUI();
}

void MainWindow::showHelp() { QDesktopServices::openUrl(QUrl(QLatin1String(update::kRepositoryUrl) + QStringLiteral("/blob/main/docs/USER_GUIDE.md"))); }

void MainWindow::checkForUpdatesAtStartup() { updateChecker_->checkAtStartup(); }

void MainWindow::selectUICulture() {
    // Util.SelectUICulture(showRestartInformation: true)
    SelectUICultureForm form(this);
    const QString current = applicationSettings_->uiCulture();
    form.setUiCulture(current.isEmpty() ? QLocale::system().name() : current);
    if (form.exec() != QDialog::Accepted) return;
    if (!current.isEmpty() && form.uiCulture() == current) return;
    applicationSettings_->setUiCulture(form.uiCulture());
    applicationSettings_->save();
    QMessageBox::information(this, QStringLiteral("FastRoute"), Strings::UICultureChangeTakesEffectAtNextRestart());
}

void MainWindow::handleCommandLine(const QStringList& args) {
    if (args.size() == 2 && args[0].toLower() == "/openingoogleearth") {
        openInGoogleEarthFromCommandLine(args[1]);
        return;
    }
    if (args.size() == 2 && args[0].toLower() == "/map") {
        openEventMap(args[1]);
        return;
    }
    if (args.size() == 1 && !openDocumentWithFileName(args[0], false)) newDocument(args[0]);
}

void MainWindow::openInGoogleEarthFromCommandLine(const QString& fileName) {
    const WaypointAttribute attribute = WaypointAttribute::Pace;
    auto p = std::make_shared<exporters::ColorRangeProperties>();
    p->setNumericConverter(getNumericConverterFromWaypointAttribute(attribute));
    p->setScaleCreator(std::make_shared<numeric::TimeScaleCreator>(210.0, 1200.0, 10, false));
    p->setScaleCaption(WaypointAttributeString(attribute).name());
    p->setScaleUnit(WaypointAttributeString(attribute).unit());
    openInGoogleEarth(fileName, attribute, std::nullopt, p);
    applicationSettings_->save();
    QTimer::singleShot(0, qApp, &QApplication::quit);
}

namespace {
bool isQuickRouteJpeg(const QString& fileName) {
    try {
        return io::QuickRouteJpegExtensionData::fromJpegFile(fileName) != nullptr;
    } catch (const std::exception&) {
        return false;
    }
}
}  // namespace

void MainWindow::handleDroppedFiles(const QMimeData* data) {
    DragDropManager manager;
    // FastRoute: a map image or route starts "Add event"; a JPEG is a document only if it has QuickRoute data.
    std::vector<QString> eventFiles;
    QString document;
    for (const QString& f : manager.getDroppedFileNames(data)) {
        if (!QFileInfo(f).isFile()) continue;
        if (f.endsWith(".qrt", Qt::CaseInsensitive) ||
            ((f.endsWith(".jpg", Qt::CaseInsensitive) || f.endsWith(".jpeg", Qt::CaseInsensitive)) && isQuickRouteJpeg(f)))
            document = f;
        else if (AddEventForm::isSupportedFile(f))
            eventFiles.push_back(f);
    }
    if (!document.isEmpty()) {
        openDocumentWithFileName(document, true);
        return;
    }
    if (!eventFiles.empty()) {
        addEvent(eventFiles);
        return;
    }
    const auto names = manager.getDroppedFileNames(data, FileFormatManager::getQuickRouteFileExtensions());
    if (!names.empty())
        openDocumentWithFileName(names[0], true);
    else
        QMessageBox::critical(this, QStringLiteral("FastRoute"), Strings::Error_InvalidQuickRouteFile());
}

void MainWindow::dragEnterEvent(QDragEnterEvent* e) {
    if (!DragDropManager::hasFiles(e->mimeData())) return;
    e->setDropAction(Qt::CopyAction);
    e->accept();
}

void MainWindow::dropEvent(QDropEvent* e) {
    e->setDropAction(Qt::CopyAction);
    e->accept();
    // Defer so the drag source is released before modal dialogs show.
    auto* copy = new QMimeData();
    if (e->mimeData()->hasUrls()) copy->setUrls(e->mimeData()->urls());
    else copy->setText(e->mimeData()->text());
    QTimer::singleShot(0, this, [this, copy] {
        handleDroppedFiles(copy);
        delete copy;
    });
}

void MainWindow::closeEvent(QCloseEvent* e) {
    if (documentChanged_ && querySaveDocument() == QMessageBox::Cancel) {
        e->ignore();
        return;
    }
    applicationSettings_->setWindowState(isMaximized() ? FormWindowState::Maximized : FormWindowState::Normal);
    if (!isMaximized()) {
        applicationSettings_->setWindowSize(size());
        applicationSettings_->setWindowLocation(pos());
    }
    applicationSettings_->save();
    e->accept();
}

void MainWindow::resizeEvent(QResizeEvent* e) {
    QMainWindow::resizeEvent(e);
    fitHeader();
    calculateMomentaneousInfoLabelRectangles();
}

void MainWindow::changeEvent(QEvent* e) {
    if (e->type() == QEvent::LanguageChange) retranslateUi();
    QMainWindow::changeEvent(e);
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event) {
    if (event->type() == QEvent::Resize || event->type() == QEvent::LayoutRequest) {
        if (watched == canvas_ && event->type() == QEvent::Resize) {
            // Round the map's corners to follow its card.
            QBitmap mask(canvas_->size());
            mask.fill(Qt::color0);
            QPainter p(&mask);
            p.setPen(Qt::NoPen);
            p.setBrush(Qt::color1);
            p.drawRoundedRect(canvas_->rect(), 11, 11);
            p.end();
            canvas_->setMask(mask);
        }
    }
    if (event->type() == QEvent::FocusOut) {
        // *_Leave handlers
        if (watched == colorRangeStartValue_) colorRangeStartValueLeave();
        else if (watched == colorRangeEndValue_) colorRangeEndValueLeave();
        else if (watched == smoothingIntervalLength_) validateAndFormatSmoothingIntervalLengthValue();
        else if (watched == circleTimeRadius_) validateAndFormatCircleTimeRadiusValue();
        else if (watched == lapHistogramBinWidth_) validateAndFormatLapHistogramBinWidthValue();
        else if (watched == toolStripZoom_) updateZoom();
    } else if (event->type() == QEvent::Leave && watched == lineGraph_) {
        lineGraph_->setHoverXValue(std::nullopt);
        resetMomentaneousInfo();
    } else if (event->type() == QEvent::MouseButtonPress && watched == gradientAlphaAdjustment_) {
        if (static_cast<QMouseEvent*>(event)->button() == Qt::RightButton) {
            gradientAlphaAdjustment_->setValue(0);
            gradientAlphaAdjustmentReleased();
            return true;
        }
    } else if (event->type() == QEvent::KeyPress && watched == laps_) {
        auto* ke = static_cast<QKeyEvent*>(event);
        if (ke->key() == Qt::Key_Delete && ke->modifiers() == Qt::NoModifier) {
            const int index = selectedLapRow();
            if (index > -1 && index < lapModel_->rowCount() - 1)
                canvas_->deleteLap((*canvas_->currentSession()->laps())[lapInfoList_[static_cast<size_t>(index)]->index()]);
            return true;
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

}  // namespace fr::ui
