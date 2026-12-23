#include "ui/dialogs/ApplicationSettingsEditor.h"

#include "core/ApplicationSettings.h"

#include <QHeaderView>
#include <QLocale>
#include <QRegularExpression>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace fr::ui {

namespace {
QString sizeToString(const QSize& s) { return QStringLiteral("%1; %2").arg(s.width()).arg(s.height()); }
QString pointToString(const QPoint& p) { return QStringLiteral("%1; %2").arg(p.x()).arg(p.y()); }
bool parsePair(const QString& s, int& a, int& b) {
    const QStringList parts = s.split(QRegularExpression(QStringLiteral("[;,]")));
    if (parts.size() != 2) return false;
    bool ok1 = false, ok2 = false;
    a = parts[0].trimmed().toInt(&ok1);
    b = parts[1].trimmed().toInt(&ok2);
    return ok1 && ok2;
}
template <typename T>
QString collectionString(const std::vector<T>& v) {
    return QStringLiteral("(Collection) [%1]").arg(v.size());
}
}  // namespace

ApplicationSettingsEditor::ApplicationSettingsEditor(QWidget* parent) : QDialog(parent) {
    setWindowTitle(QStringLiteral("ApplicationSettings"));
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);
    resize(292, 262);
    propertyGrid_ = new QTableWidget(0, 2, this);
    propertyGrid_->horizontalHeader()->setVisible(false);
    propertyGrid_->verticalHeader()->setVisible(false);
    propertyGrid_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    propertyGrid_->horizontalHeader()->setStretchLastSection(true);
    propertyGrid_->setSelectionBehavior(QAbstractItemView::SelectRows);
    propertyGrid_->setSelectionMode(QAbstractItemView::SingleSelection);
    connect(propertyGrid_, &QTableWidget::itemChanged, this, &ApplicationSettingsEditor::itemChanged);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->addWidget(propertyGrid_);
}

void ApplicationSettingsEditor::setApplicationSettings(const ApplicationSettingsPtr& value) {
    applicationSettings_ = value;
    populate();
}

void ApplicationSettingsEditor::populate() {
    properties_.clear();
    const ApplicationSettingsPtr s = applicationSettings_;
    if (s) {
        auto boolProperty = [&](const QString& name, std::function<bool()> get, std::function<void(bool)> set) {
            properties_.push_back({name, [get] { return QVariant(get()); }, [set](const QVariant& v) { set(v.toBool()); return true; }});
        };
        auto doubleProperty = [&](const QString& name, std::function<double()> get, std::function<void(double)> set) {
            properties_.push_back({name, [get] { return QVariant(get()); }, [set](const QVariant& v) {
                                       bool ok = false;
                                       const double d = QLocale().toDouble(v.toString(), &ok);
                                       if (ok) set(d);
                                       return ok;
                                   }});
        };
        boolProperty(QStringLiteral("AutoAdjustColorRangeInterval"), [s] { return s->autoAdjustColorRangeInterval(); },
                     [s](bool v) { s->setAutoAdjustColorRangeInterval(v); });
        boolProperty(QStringLiteral("BottomPanelVisible"), [s] { return s->bottomPanelVisible(); }, [s](bool v) { s->setBottomPanelVisible(v); });
        boolProperty(QStringLiteral("CheckForUpdates"), [s] { return s->checkForUpdates(); }, [s](bool v) { s->setCheckForUpdates(v); });
        properties_.push_back({QStringLiteral("DefaultDocumentSettings"), [] { return QVariant(QStringLiteral("DocumentSettings")); }, nullptr});
        properties_.push_back({QStringLiteral("DatabaseFolder"), [s] { return QVariant(s->databaseFolder()); }, [s](const QVariant& v) {
                                   s->setDatabaseFolder(v.toString());
                                   return true;
                               }});
        properties_.push_back({QStringLiteral("DontRemindAboutVersions"), [s] { return QVariant(collectionString(s->dontRemindAboutVersions())); }, nullptr});
        doubleProperty(QStringLiteral("ExportImagePercentualImageSize"), [s] { return s->exportImagePercentualImageSize(); },
                       [s](double v) { s->setExportImagePercentualImageSize(v); });
        doubleProperty(QStringLiteral("ExportImageQuality"), [s] { return s->exportImageQuality(); }, [s](double v) { s->setExportImageQuality(v); });
        properties_.push_back({QStringLiteral("HistogramHeight"), [s] { return QVariant(s->histogramHeight()); }, [s](const QVariant& v) {
                                   bool ok = false;
                                   const int i = v.toString().toInt(&ok);
                                   if (ok) s->setHistogramHeight(i);
                                   return ok;
                               }});
        properties_.push_back({QStringLiteral("LapPropertyTypes"), [s] { return QVariant(collectionString(s->lapPropertyTypes())); }, nullptr});
        properties_.push_back({QStringLiteral("MomentaneousInfoPropertyTypes"),
                               [s] { return QVariant(collectionString(s->momentaneousInfoPropertyTypes())); }, nullptr});
        properties_.push_back({QStringLiteral("RecentDocumentFileNames"), [s] { return QVariant(collectionString(s->recentDocumentFileNames())); }, nullptr});
        properties_.push_back({QStringLiteral("RecentMapImageFileNames"), [s] { return QVariant(collectionString(s->recentMapImageFileNames())); }, nullptr});
        properties_.push_back({QStringLiteral("RecentPersons"), [s] { return QVariant(collectionString(s->recentPersons())); }, nullptr});
        properties_.push_back({QStringLiteral("RecentRouteFileNames"), [s] { return QVariant(collectionString(s->recentRouteFileNames())); }, nullptr});
        boolProperty(QStringLiteral("RightPanelVisible"), [s] { return s->rightPanelVisible(); }, [s](bool v) { s->setRightPanelVisible(v); });
        properties_.push_back({QStringLiteral("UiCulture"), [s] { return QVariant(s->uiCulture()); }, [s](const QVariant& v) {
                                   s->setUiCulture(v.toString());
                                   return true;
                               }});
        properties_.push_back({QStringLiteral("WindowLocation"), [s] { return QVariant(pointToString(s->windowLocation())); }, [s](const QVariant& v) {
                                   int a, b;
                                   if (!parsePair(v.toString(), a, b)) return false;
                                   s->setWindowLocation(QPoint(a, b));
                                   return true;
                               }});
        properties_.push_back({QStringLiteral("WindowSize"), [s] { return QVariant(sizeToString(s->windowSize())); }, [s](const QVariant& v) {
                                   int a, b;
                                   if (!parsePair(v.toString(), a, b)) return false;
                                   s->setWindowSize(QSize(a, b));
                                   return true;
                               }});
        properties_.push_back({QStringLiteral("WindowState"), [s] {
                                   switch (s->windowState()) {
                                   case FormWindowState::Minimized: return QVariant(QStringLiteral("Minimized"));
                                   case FormWindowState::Maximized: return QVariant(QStringLiteral("Maximized"));
                                   default: return QVariant(QStringLiteral("Normal"));
                                   }
                               }, nullptr});
    }

    populating_ = true;
    propertyGrid_->setRowCount(static_cast<int>(properties_.size()));
    for (int row = 0; row < static_cast<int>(properties_.size()); row++) {
        const Property& p = properties_[row];
        auto* nameItem = new QTableWidgetItem(p.name);
        nameItem->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        propertyGrid_->setItem(row, 0, nameItem);
        const QVariant value = p.get();
        auto* valueItem = new QTableWidgetItem();
        if (value.typeId() == QMetaType::Bool) {
            valueItem->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | (p.set ? Qt::ItemIsUserCheckable : Qt::NoItemFlags));
            valueItem->setCheckState(value.toBool() ? Qt::Checked : Qt::Unchecked);
            valueItem->setText(value.toBool() ? QStringLiteral("True") : QStringLiteral("False"));
        } else {
            valueItem->setText(value.typeId() == QMetaType::Double ? QLocale().toString(value.toDouble()) : value.toString());
            valueItem->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | (p.set ? Qt::ItemIsEditable : Qt::NoItemFlags));
            if (!p.set) valueItem->setForeground(palette().color(QPalette::Disabled, QPalette::Text));
        }
        propertyGrid_->setItem(row, 1, valueItem);
    }
    populating_ = false;
}

void ApplicationSettingsEditor::itemChanged(QTableWidgetItem* item) {
    if (populating_ || item->column() != 1) return;
    const int row = item->row();
    if (row < 0 || row >= static_cast<int>(properties_.size()) || !properties_[row].set) return;
    const Property& p = properties_[row];
    if (item->flags() & Qt::ItemIsUserCheckable) p.set(item->checkState() == Qt::Checked);
    else p.set(item->text());
    // Re-display the stored value (invalid input reverts, like the PropertyGrid).
    populating_ = true;
    const QVariant value = p.get();
    if (value.typeId() == QMetaType::Bool) item->setText(value.toBool() ? QStringLiteral("True") : QStringLiteral("False"));
    else item->setText(value.typeId() == QMetaType::Double ? QLocale().toString(value.toDouble()) : value.toString());
    populating_ = false;
}

}  // namespace fr::ui
