#include "core/SettingsJson.h"

namespace fr::json {

QJsonValue fromColor(const QColor& c) {
    return QString::asprintf("#%08X", static_cast<unsigned>(colorToArgb(c)));
}

QColor toColor(const QJsonValue& v, const QColor& defaultValue) {
    if (v.isDouble()) return colorFromArgbInt(static_cast<int32_t>(static_cast<int64_t>(v.toDouble())));
    if (v.isString()) {
        QString s = v.toString().trimmed();
        if (s.startsWith('#')) s = s.mid(1);
        bool ok = false;
        const uint32_t argb = s.toUInt(&ok, 16);
        if (ok && s.size() == 8) return colorFromArgbInt(static_cast<int32_t>(argb));
        if (ok && s.size() == 6) return colorFromArgbInt(static_cast<int32_t>(0xFF000000u | argb));
    }
    return defaultValue;
}

QJsonValue fromInterval(const Interval& i) { return QJsonArray{i.start(), i.end()}; }

Interval toInterval(const QJsonValue& v, const Interval& defaultValue) {
    if (!v.isArray()) return defaultValue;
    const QJsonArray a = v.toArray();
    if (a.size() != 2 || !a[0].isDouble() || !a[1].isDouble()) return defaultValue;
    if (a[1].toDouble() < a[0].toDouble()) return defaultValue;
    return Interval(a[0].toDouble(), a[1].toDouble());
}

double toDouble(const QJsonObject& o, const char* key, double defaultValue) {
    const QJsonValue v = o.value(QLatin1String(key));
    return v.isDouble() ? v.toDouble() : defaultValue;
}

int toInt(const QJsonObject& o, const char* key, int defaultValue) {
    const QJsonValue v = o.value(QLatin1String(key));
    return v.isDouble() ? v.toInt(defaultValue) : defaultValue;
}

bool toBool(const QJsonObject& o, const char* key, bool defaultValue) {
    const QJsonValue v = o.value(QLatin1String(key));
    return v.isBool() ? v.toBool() : defaultValue;
}

QString toString(const QJsonObject& o, const char* key, const QString& defaultValue) {
    const QJsonValue v = o.value(QLatin1String(key));
    return v.isString() ? v.toString() : defaultValue;
}

QJsonValue fromStringList(const std::vector<QString>& list) {
    QJsonArray a;
    for (const QString& s : list) a.append(s);
    return a;
}

std::vector<QString> toStringList(const QJsonValue& v) {
    std::vector<QString> list;
    if (!v.isArray()) return list;
    for (const QJsonValue& e : v.toArray())
        if (e.isString()) list.push_back(e.toString());
    return list;
}

}  // namespace fr::json
