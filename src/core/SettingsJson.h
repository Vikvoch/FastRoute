// Small JSON helpers shared by the settings classes (FastRoute-specific: the original used
// BinaryFormatter; FastRoute persists settings as JSON).
#pragma once

#include "core/Foundation.h"

#include <QColor>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>

namespace fr::json {

// Colors are stored as "#AARRGGBB" strings; integers (Color.ToArgb()) are also accepted when reading.
QJsonValue fromColor(const QColor& c);
QColor toColor(const QJsonValue& v, const QColor& defaultValue);

QJsonValue fromInterval(const Interval& i);
Interval toInterval(const QJsonValue& v, const Interval& defaultValue);

double toDouble(const QJsonObject& o, const char* key, double defaultValue);
int toInt(const QJsonObject& o, const char* key, int defaultValue);
bool toBool(const QJsonObject& o, const char* key, bool defaultValue);
QString toString(const QJsonObject& o, const char* key, const QString& defaultValue);
QJsonValue fromStringList(const std::vector<QString>& list);
std::vector<QString> toStringList(const QJsonValue& v);

}  // namespace fr::json
