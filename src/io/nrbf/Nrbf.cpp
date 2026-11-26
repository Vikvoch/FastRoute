#include "io/nrbf/Nrbf.h"

#include <QLocale>

#include <array>
#include <cmath>

namespace fr::io::nrbf {

const QString MscorlibLibraryName = QStringLiteral("mscorlib, Version=2.0.0.0, Culture=neutral, PublicKeyToken=b77a5c561934e089");
const QString SystemDrawingLibraryName =
    QStringLiteral("System.Drawing, Version=2.0.0.0, Culture=neutral, PublicKeyToken=b03f5f7f11d50a3a");

QString toString(PrimitiveType t) {
    switch (t) {
    case PrimitiveType::None: return QStringLiteral("None");
    case PrimitiveType::Boolean: return QStringLiteral("Boolean");
    case PrimitiveType::Byte: return QStringLiteral("Byte");
    case PrimitiveType::Char: return QStringLiteral("Char");
    case PrimitiveType::Decimal: return QStringLiteral("Decimal");
    case PrimitiveType::Double: return QStringLiteral("Double");
    case PrimitiveType::Int16: return QStringLiteral("Int16");
    case PrimitiveType::Int32: return QStringLiteral("Int32");
    case PrimitiveType::Int64: return QStringLiteral("Int64");
    case PrimitiveType::SByte: return QStringLiteral("SByte");
    case PrimitiveType::Single: return QStringLiteral("Single");
    case PrimitiveType::TimeSpan: return QStringLiteral("TimeSpan");
    case PrimitiveType::DateTime: return QStringLiteral("DateTime");
    case PrimitiveType::UInt16: return QStringLiteral("UInt16");
    case PrimitiveType::UInt32: return QStringLiteral("UInt32");
    case PrimitiveType::UInt64: return QStringLiteral("UInt64");
    case PrimitiveType::Null: return QStringLiteral("Null");
    case PrimitiveType::String: return QStringLiteral("String");
    }
    return QStringLiteral("?%1").arg(static_cast<int>(t));
}

QString toString(BinaryType t) {
    switch (t) {
    case BinaryType::Primitive: return QStringLiteral("Primitive");
    case BinaryType::String: return QStringLiteral("String");
    case BinaryType::Object: return QStringLiteral("Object");
    case BinaryType::SystemClass: return QStringLiteral("SystemClass");
    case BinaryType::Class: return QStringLiteral("Class");
    case BinaryType::ObjectArray: return QStringLiteral("ObjectArray");
    case BinaryType::StringArray: return QStringLiteral("StringArray");
    case BinaryType::PrimitiveArray: return QStringLiteral("PrimitiveArray");
    }
    return QStringLiteral("?%1").arg(static_cast<int>(t));
}

QString TypeInfo::toString() const {
    switch (binaryType) {
    case BinaryType::Primitive: return nrbf::toString(primitive);
    case BinaryType::PrimitiveArray: return nrbf::toString(primitive) + QStringLiteral("[]");
    case BinaryType::String: return QStringLiteral("String");
    case BinaryType::Object: return QStringLiteral("Object");
    case BinaryType::ObjectArray: return QStringLiteral("Object[]");
    case BinaryType::StringArray: return QStringLiteral("String[]");
    case BinaryType::SystemClass: return className;
    case BinaryType::Class: return className;
    }
    return {};
}

// ---------------------------------------------------------------------------
// Value
// ---------------------------------------------------------------------------
Value Value::fromBool(bool v) {
    Value r;
    r.kind_ = Kind::Bool;
    r.prim_ = PrimitiveType::Boolean;
    r.data_ = v;
    return r;
}

Value Value::fromInt(int64_t v, PrimitiveType p) {
    Value r;
    r.kind_ = Kind::Int;
    r.prim_ = p;
    r.data_ = v;
    return r;
}

Value Value::fromUInt(uint64_t v, PrimitiveType p) {
    Value r;
    r.kind_ = Kind::UInt;
    r.prim_ = p;
    r.data_ = v;
    return r;
}

Value Value::fromDouble(double v) {
    Value r;
    r.kind_ = Kind::Double;
    r.prim_ = PrimitiveType::Double;
    r.data_ = v;
    return r;
}

Value Value::fromSingle(float v) {
    Value r;
    r.kind_ = Kind::Double;
    r.prim_ = PrimitiveType::Single;
    r.data_ = static_cast<double>(v);
    return r;
}

Value Value::fromChar(QChar c) {
    Value r;
    r.kind_ = Kind::Char;
    r.prim_ = PrimitiveType::Char;
    r.data_ = QString(c);
    return r;
}

Value Value::fromString(const QString& s) {
    if (s.isNull()) return Value();
    Value r;
    r.kind_ = Kind::String;
    r.prim_ = PrimitiveType::String;
    r.data_ = s;
    return r;
}

Value Value::fromDecimal(const QString& invariantText) {
    Value r;
    r.kind_ = Kind::Decimal;
    r.prim_ = PrimitiveType::Decimal;
    r.data_ = invariantText;
    return r;
}

Value Value::fromDateTimeRaw(uint64_t dateData) {
    Value r;
    r.kind_ = Kind::DateTime;
    r.prim_ = PrimitiveType::DateTime;
    r.data_ = dateData;
    return r;
}

Value Value::fromTimeSpanTicks(int64_t ticks) {
    Value r;
    r.kind_ = Kind::TimeSpan;
    r.prim_ = PrimitiveType::TimeSpan;
    r.data_ = ticks;
    return r;
}

Value Value::fromBytes(const QByteArray& bytes) {
    Value r;
    r.kind_ = Kind::Bytes;
    r.prim_ = PrimitiveType::Byte;
    r.data_ = bytes;
    return r;
}

Value Value::fromObject(ObjectPtr o) {
    if (!o) return Value();
    Value r;
    r.kind_ = Kind::Object;
    r.prim_ = PrimitiveType::None;
    r.data_ = std::move(o);
    return r;
}

Value Value::fromArray(ArrayPtr a) {
    if (!a) return Value();
    Value r;
    r.kind_ = Kind::Array;
    r.prim_ = PrimitiveType::None;
    r.data_ = std::move(a);
    return r;
}

Value Value::fromPrimitive(PrimitiveType p, int64_t integral) {
    switch (p) {
    case PrimitiveType::Boolean: return fromBool(integral != 0);
    case PrimitiveType::SByte:
    case PrimitiveType::Int16:
    case PrimitiveType::Int32:
    case PrimitiveType::Int64: return fromInt(integral, p);
    case PrimitiveType::Byte:
    case PrimitiveType::UInt16:
    case PrimitiveType::UInt32:
    case PrimitiveType::UInt64: return fromUInt(static_cast<uint64_t>(integral), p);
    case PrimitiveType::Double: return fromDouble(static_cast<double>(integral));
    case PrimitiveType::Single: return fromSingle(static_cast<float>(integral));
    case PrimitiveType::TimeSpan: return fromTimeSpanTicks(integral);
    case PrimitiveType::DateTime: return fromDateTimeRaw(static_cast<uint64_t>(integral));
    case PrimitiveType::Decimal: return fromDecimal(QString::number(integral));
    case PrimitiveType::Char: return fromChar(QChar(static_cast<char16_t>(integral)));
    default: return Value();
    }
}

bool Value::isPrimitive() const {
    switch (kind_) {
    case Kind::Bool:
    case Kind::Int:
    case Kind::UInt:
    case Kind::Double:
    case Kind::Char:
    case Kind::Decimal:
    case Kind::DateTime:
    case Kind::TimeSpan: return true;
    default: return false;
    }
}

bool Value::toBool() const {
    switch (kind_) {
    case Kind::Bool: return std::get<bool>(data_);
    case Kind::Int: return std::get<int64_t>(data_) != 0;
    case Kind::UInt: return std::get<uint64_t>(data_) != 0;
    case Kind::Double: return std::get<double>(data_) != 0.0;
    default: return false;
    }
}

int64_t Value::toInt64() const {
    switch (kind_) {
    case Kind::Bool: return std::get<bool>(data_) ? 1 : 0;
    case Kind::Int:
    case Kind::TimeSpan: return std::get<int64_t>(data_);
    case Kind::UInt:
    case Kind::DateTime: return static_cast<int64_t>(std::get<uint64_t>(data_));
    case Kind::Double: return static_cast<int64_t>(std::get<double>(data_));
    case Kind::Decimal: return static_cast<int64_t>(std::get<QString>(data_).toDouble());
    case Kind::Char: return std::get<QString>(data_).isEmpty() ? 0 : std::get<QString>(data_).at(0).unicode();
    case Kind::Object: {
        // Boxed enum.
        auto o = std::get<ObjectPtr>(data_);
        if (o) {
            if (const Value* v = o->member(QStringLiteral("value__"))) return v->toInt64();
        }
        return 0;
    }
    default: return 0;
    }
}

uint64_t Value::toUInt64() const {
    if (kind_ == Kind::UInt || kind_ == Kind::DateTime) return std::get<uint64_t>(data_);
    return static_cast<uint64_t>(toInt64());
}

double Value::toDouble() const {
    switch (kind_) {
    case Kind::Double: return std::get<double>(data_);
    case Kind::Int: return static_cast<double>(std::get<int64_t>(data_));
    case Kind::UInt: return static_cast<double>(std::get<uint64_t>(data_));
    case Kind::Bool: return std::get<bool>(data_) ? 1.0 : 0.0;
    case Kind::Decimal: return QLocale::c().toDouble(std::get<QString>(data_));
    case Kind::TimeSpan: return static_cast<double>(std::get<int64_t>(data_));
    default: return 0.0;
    }
}

QString Value::toString() const {
    switch (kind_) {
    case Kind::String:
    case Kind::Char:
    case Kind::Decimal: return std::get<QString>(data_);
    default: return QString();
    }
}

uint64_t Value::dateTimeRaw() const {
    if (kind_ == Kind::DateTime || kind_ == Kind::UInt) return std::get<uint64_t>(data_);
    if (kind_ == Kind::Int) return static_cast<uint64_t>(std::get<int64_t>(data_));
    return 0;
}

TimeSpan Value::toTimeSpan() const {
    if (kind_ == Kind::TimeSpan || kind_ == Kind::Int) return TimeSpan(std::get<int64_t>(data_));
    if (kind_ == Kind::Object) {
        // A TimeSpan boxed as a class has a single "_ticks" member.
        auto o = std::get<ObjectPtr>(data_);
        if (o && o->has(QStringLiteral("_ticks"))) return TimeSpan(o->getInt64(QStringLiteral("_ticks")));
    }
    return TimeSpan();
}

QByteArray Value::toBytes() const {
    if (kind_ == Kind::Bytes) return std::get<QByteArray>(data_);
    if (kind_ == Kind::Array) {
        auto a = std::get<ArrayPtr>(data_);
        if (a && a->elementType.binaryType == BinaryType::Primitive &&
            (a->elementType.primitive == PrimitiveType::Byte || a->elementType.primitive == PrimitiveType::SByte)) {
            QByteArray r;
            r.reserve(static_cast<qsizetype>(a->items.size()));
            for (const auto& v : a->items) r.append(static_cast<char>(v.toInt64()));
            return r;
        }
    }
    return {};
}

ObjectPtr Value::object() const {
    if (kind_ == Kind::Object) return std::get<ObjectPtr>(data_);
    return nullptr;
}

ArrayPtr Value::array() const {
    if (kind_ == Kind::Array) return std::get<ArrayPtr>(data_);
    return nullptr;
}

QString Value::className() const {
    if (auto o = object()) return o->className;
    return {};
}

QString Value::debugString() const {
    switch (kind_) {
    case Kind::Null: return QStringLiteral("null");
    case Kind::Bool: return std::get<bool>(data_) ? QStringLiteral("true") : QStringLiteral("false");
    case Kind::Int: return QString::number(std::get<int64_t>(data_));
    case Kind::UInt: return QString::number(std::get<uint64_t>(data_));
    case Kind::Double: return QString::number(std::get<double>(data_), 'g', 17);
    case Kind::Char: return QStringLiteral("'%1'").arg(std::get<QString>(data_));
    case Kind::String: {
        QString s = std::get<QString>(data_);
        if (s.size() > 60) s = s.left(57) + QStringLiteral("...");
        return QStringLiteral("\"%1\"").arg(s);
    }
    case Kind::Decimal: return std::get<QString>(data_) + QStringLiteral("m");
    case Kind::DateTime: {
        const DateTime dt = toDateTime();
        static const char* kinds[] = {"Unspecified", "Utc", "Local"};
        return QStringLiteral("DateTime(%1, %2)").arg(dt.toIsoString(true)).arg(QLatin1String(kinds[static_cast<int>(dt.kind())]));
    }
    case Kind::TimeSpan: return QStringLiteral("TimeSpan(%1)").arg(TimeSpan(std::get<int64_t>(data_)).toString());
    case Kind::Bytes: return QStringLiteral("byte[%1]").arg(std::get<QByteArray>(data_).size());
    case Kind::Object: return QStringLiteral("{%1}").arg(std::get<ObjectPtr>(data_)->className);
    case Kind::Array: {
        auto a = std::get<ArrayPtr>(data_);
        return QStringLiteral("%1[%2]").arg(a->elementType.toString()).arg(a->items.size());
    }
    }
    return {};
}

// ---------------------------------------------------------------------------
// Object
// ---------------------------------------------------------------------------
QString Object::shortClassName() const {
    QString n = className;
    const int gen = n.indexOf(QLatin1Char('['));
    if (gen >= 0) n = n.left(gen);
    const int dot = n.lastIndexOf(QLatin1Char('.'));
    if (dot >= 0) n = n.mid(dot + 1);
    return n;
}

const Value* Object::member(const QString& name) const {
    for (const auto& m : members)
        if (m.name == name) return &m.value;
    return nullptr;
}

Value* Object::member(const QString& name) {
    for (auto& m : members)
        if (m.name == name) return &m.value;
    return nullptr;
}

const Value& Object::get(const QString& name) const {
    static const Value nullValue;
    const Value* v = member(name);
    return v ? *v : nullValue;
}

Object& Object::set(const QString& name, const Value& v, std::optional<TypeInfo> type) {
    for (auto& m : members) {
        if (m.name == name) {
            m.value = v;
            if (type) m.type = type;
            return *this;
        }
    }
    members.push_back(Member{name, v, std::move(type)});
    return *this;
}

bool Object::getBool(const QString& name, bool def) const {
    const Value v = unwrapNullable(get(name));
    return v.isNull() ? def : v.toBool();
}

int Object::getInt(const QString& name, int def) const {
    const Value v = unwrapNullable(get(name));
    return v.isNull() ? def : static_cast<int>(v.toInt64());
}

int64_t Object::getInt64(const QString& name, int64_t def) const {
    const Value v = unwrapNullable(get(name));
    return v.isNull() ? def : v.toInt64();
}

double Object::getDouble(const QString& name, double def) const {
    const Value v = unwrapNullable(get(name));
    return v.isNull() ? def : v.toDouble();
}

QString Object::getString(const QString& name, const QString& def) const {
    const Value& v = get(name);
    return v.isNull() ? def : v.toString();
}

DateTime Object::getDateTime(const QString& name, const DateTime& def) const {
    const Value v = unwrapNullable(get(name));
    return v.isNull() ? def : v.toDateTime();
}

TimeSpan Object::getTimeSpan(const QString& name, const TimeSpan& def) const {
    const Value v = unwrapNullable(get(name));
    return v.isNull() ? def : v.toTimeSpan();
}

QByteArray Object::getBytes(const QString& name) const { return get(name).toBytes(); }

ObjectPtr Object::getObject(const QString& name) const { return get(name).object(); }

ArrayPtr Object::getArray(const QString& name) const { return get(name).array(); }

int64_t Object::getEnum(const QString& name, int64_t def) const { return enumValue(get(name), def); }

std::optional<double> Object::getNullableDouble(const QString& name) const {
    const Value v = unwrapNullable(get(name));
    if (v.isNull()) return std::nullopt;
    return v.toDouble();
}

std::optional<int64_t> Object::getNullableInt(const QString& name) const {
    const Value v = unwrapNullable(get(name));
    if (v.isNull()) return std::nullopt;
    return v.toInt64();
}

std::optional<bool> Object::getNullableBool(const QString& name) const {
    const Value v = unwrapNullable(get(name));
    if (v.isNull()) return std::nullopt;
    return v.toBool();
}

std::vector<Value> Object::getList(const QString& name) const { return listItems(get(name)); }

std::vector<std::pair<Value, Value>> Object::getDictionary(const QString& name) const { return dictionaryEntries(get(name)); }

QColor Object::getColor(const QString& name, const QColor& def) const {
    const Value& v = get(name);
    if (v.isNull()) return def;
    return colorFromValue(v);
}

QByteArray Object::getBitmapData(const QString& name) const { return bitmapData(get(name)); }

// ---------------------------------------------------------------------------
// Array
// ---------------------------------------------------------------------------
ArrayPtr Array::createObjectArray(std::vector<Value> items) {
    auto a = std::make_shared<Array>();
    a->recordKind = RecordKind::SingleObject;
    a->elementType = TypeInfo::object();
    a->items = std::move(items);
    a->syncLength();
    return a;
}

ArrayPtr Array::createStringArray(std::vector<Value> items) {
    auto a = std::make_shared<Array>();
    a->recordKind = RecordKind::SingleString;
    a->elementType = TypeInfo::string();
    a->items = std::move(items);
    a->syncLength();
    return a;
}

ArrayPtr Array::createPrimitiveArray(PrimitiveType p, std::vector<Value> items) {
    auto a = std::make_shared<Array>();
    a->recordKind = RecordKind::SinglePrimitive;
    a->elementType = TypeInfo::primitiveType(p);
    a->items = std::move(items);
    a->syncLength();
    return a;
}

ArrayPtr Array::createTypedArray(const TypeInfo& elementType, std::vector<Value> items) {
    auto a = std::make_shared<Array>();
    a->recordKind = RecordKind::BinaryArray;
    a->arrayType = BinaryArrayType::Single;
    a->elementType = elementType;
    a->items = std::move(items);
    a->syncLength();
    return a;
}

// ---------------------------------------------------------------------------
// Framework shape helpers
// ---------------------------------------------------------------------------
static bool classIs(const ObjectPtr& o, const char* prefix) {
    return o && o->className.startsWith(QLatin1String(prefix));
}

std::vector<Value> listItems(const Value& v) {
    if (v.isNull()) return {};
    if (auto a = v.array()) return a->items;
    if (v.isBytes()) {
        std::vector<Value> r;
        const QByteArray b = v.toBytes();
        r.reserve(static_cast<size_t>(b.size()));
        for (char c : b) r.push_back(Value::fromByte(static_cast<uint8_t>(c)));
        return r;
    }
    if (auto o = v.object()) {
        if (classIs(o, "Wintellect.PowerCollections.OrderedBag`1") || classIs(o, "Wintellect.PowerCollections.RedBlackTree`1"))
            return orderedBagItems(v);
        // List`1 and classes derived from it serialise _items/_size (derived classes may
        // prefix member names with "List`1+").
        const Value* items = o->member(QStringLiteral("_items"));
        const Value* size = o->member(QStringLiteral("_size"));
        if (!items) {
            for (const auto& m : o->members) {
                if (m.name.endsWith(QLatin1String("+_items"))) items = &m.value;
                if (m.name.endsWith(QLatin1String("+_size"))) size = &m.value;
            }
        }
        if (items) {
            std::vector<Value> all = listItems(*items);
            if (size) {
                const auto n = static_cast<size_t>(std::max<int64_t>(0, size->toInt64()));
                if (all.size() > n) all.resize(n);
            }
            return all;
        }
    }
    return {};
}

std::vector<std::pair<Value, Value>> dictionaryEntries(const Value& v) {
    std::vector<std::pair<Value, Value>> r;
    auto o = v.object();
    if (!o) return r;
    const Value* kvps = o->member(QStringLiteral("KeyValuePairs"));
    if (!kvps) return r;
    for (const Value& e : listItems(*kvps)) {
        auto kv = e.object();
        if (!kv) continue;
        r.emplace_back(kv->get(QStringLiteral("key")), kv->get(QStringLiteral("value")));
    }
    return r;
}

Value unwrapNullable(const Value& v) {
    auto o = v.object();
    if (o && classIs(o, "System.Nullable`1")) {
        if (!o->getBool(QStringLiteral("hasValue"))) return Value();
        return o->get(QStringLiteral("value"));
    }
    return v;
}

int64_t enumValue(const Value& v, int64_t def) {
    if (v.isNull()) return def;
    if (auto o = v.object()) {
        if (const Value* vv = o->member(QStringLiteral("value__"))) return vv->toInt64();
        return def;
    }
    return v.toInt64();
}

// .NET System.Drawing.KnownColor order (1-based).
static const char* const kKnownColorNames[] = {
    // 1..26 system colours
    "ActiveBorder", "ActiveCaption", "ActiveCaptionText", "AppWorkspace", "Control", "ControlDark", "ControlDarkDark",
    "ControlLight", "ControlLightLight", "ControlText", "Desktop", "GrayText", "Highlight", "HighlightText", "HotTrack",
    "InactiveBorder", "InactiveCaption", "InactiveCaptionText", "Info", "InfoText", "Menu", "MenuText", "ScrollBar",
    "Window", "WindowFrame", "WindowText",
    // 27 Transparent, 28..167 web colours
    "Transparent", "AliceBlue", "AntiqueWhite", "Aqua", "Aquamarine", "Azure", "Beige", "Bisque", "Black",
    "BlanchedAlmond", "Blue", "BlueViolet", "Brown", "BurlyWood", "CadetBlue", "Chartreuse", "Chocolate", "Coral",
    "CornflowerBlue", "Cornsilk", "Crimson", "Cyan", "DarkBlue", "DarkCyan", "DarkGoldenrod", "DarkGray", "DarkGreen",
    "DarkKhaki", "DarkMagenta", "DarkOliveGreen", "DarkOrange", "DarkOrchid", "DarkRed", "DarkSalmon", "DarkSeaGreen",
    "DarkSlateBlue", "DarkSlateGray", "DarkTurquoise", "DarkViolet", "DeepPink", "DeepSkyBlue", "DimGray", "DodgerBlue",
    "Firebrick", "FloralWhite", "ForestGreen", "Fuchsia", "Gainsboro", "GhostWhite", "Gold", "Goldenrod", "Gray",
    "Green", "GreenYellow", "Honeydew", "HotPink", "IndianRed", "Indigo", "Ivory", "Khaki", "Lavender", "LavenderBlush",
    "LawnGreen", "LemonChiffon", "LightBlue", "LightCoral", "LightCyan", "LightGoldenrodYellow", "LightGray",
    "LightGreen", "LightPink", "LightSalmon", "LightSeaGreen", "LightSkyBlue", "LightSlateGray", "LightSteelBlue",
    "LightYellow", "Lime", "LimeGreen", "Linen", "Magenta", "Maroon", "MediumAquamarine", "MediumBlue", "MediumOrchid",
    "MediumPurple", "MediumSeaGreen", "MediumSlateBlue", "MediumSpringGreen", "MediumTurquoise", "MediumVioletRed",
    "MidnightBlue", "MintCream", "MistyRose", "Moccasin", "NavajoWhite", "Navy", "OldLace", "Olive", "OliveDrab",
    "Orange", "OrangeRed", "Orchid", "PaleGoldenrod", "PaleGreen", "PaleTurquoise", "PaleVioletRed", "PapayaWhip",
    "PeachPuff", "Peru", "Pink", "Plum", "PowderBlue", "Purple", "Red", "RosyBrown", "RoyalBlue", "SaddleBrown",
    "Salmon", "SandyBrown", "SeaGreen", "SeaShell", "Sienna", "Silver", "SkyBlue", "SlateBlue", "SlateGray", "Snow",
    "SpringGreen", "SteelBlue", "Tan", "Teal", "Thistle", "Tomato", "Turquoise", "Violet", "Wheat", "White",
    "WhiteSmoke", "Yellow", "YellowGreen",
    // 168..174 system colours added in .NET 2.0
    "ButtonFace", "ButtonHighlight", "ButtonShadow", "GradientActiveCaption", "GradientInactiveCaption", "MenuBar",
    "MenuHighlight"};
static_assert(sizeof(kKnownColorNames) / sizeof(kKnownColorNames[0]) == 174, "KnownColor table size");

uint32_t knownColorArgb(int knownColor) {
    if (knownColor < 1 || knownColor > 174) return 0;
    if (knownColor == 27) return 0x00FFFFFFu;  // Color.Transparent
    if (knownColor >= 28 && knownColor <= 167) {
        const QColor c = QColor::fromString(QString::fromLatin1(kKnownColorNames[knownColor - 1]).toLower());
        return c.isValid() ? static_cast<uint32_t>(c.rgba()) : 0;
    }
    // System colours: Windows 10 defaults.
    static const std::array<uint32_t, 26> sys = {
        0xFFB4B4B4, 0xFF99B4D1, 0xFF000000, 0xFFABABAB, 0xFFF0F0F0, 0xFFA0A0A0, 0xFF696969, 0xFFE3E3E3, 0xFFFFFFFF,
        0xFF000000, 0xFF000000, 0xFF6D6D6D, 0xFF0078D7, 0xFFFFFFFF, 0xFF0066CC, 0xFFF4F7FC, 0xFFBFCDDB, 0xFF000000,
        0xFFFFFFE1, 0xFF000000, 0xFFF0F0F0, 0xFF000000, 0xFFC8C8C8, 0xFFFFFFFF, 0xFF646464, 0xFF000000};
    static const std::array<uint32_t, 7> sys2 = {0xFFF0F0F0, 0xFFFFFFFF, 0xFFA0A0A0, 0xFFB9D1EA,
                                                 0xFFD7E4F2, 0xFFF0F0F0, 0xFF3399FF};
    if (knownColor <= 26) return sys[static_cast<size_t>(knownColor - 1)];
    return sys2[static_cast<size_t>(knownColor - 168)];
}

QColor colorFromValue(const Value& v) {
    auto o = v.object();
    if (!o) {
        if (v.isNumeric()) return fr::colorFromArgbInt(static_cast<int32_t>(v.toInt64()));
        return QColor();
    }
    // System.Drawing.Color: short state flags: 1 = known colour valid, 2 = ARGB value valid, 8 = name valid.
    const int state = o->getInt(QStringLiteral("state"));
    const int known = o->getInt(QStringLiteral("knownColor"));
    if (state & 2) return fr::colorFromArgbInt(static_cast<int32_t>(o->getInt64(QStringLiteral("value"))));
    if ((state & 1) && known != 0) return fr::colorFromArgbInt(static_cast<int32_t>(knownColorArgb(known)));
    if (state & 8) {
        const QColor c = QColor::fromString(o->getString(QStringLiteral("name")));
        if (c.isValid()) return c;
    }
    return QColor();  // Color.Empty
}

QByteArray bitmapData(const Value& v) {
    if (v.isBytes()) return v.toBytes();
    auto o = v.object();
    if (!o) return {};
    return o->getBytes(QStringLiteral("Data"));
}

// ---------------------------------------------------------------------------
// Builders
// ---------------------------------------------------------------------------
QString assemblyQualifiedName(const QString& typeName, const QString& libraryName) {
    return QStringLiteral("[%1, %2]").arg(typeName, libraryName.isEmpty() ? MscorlibLibraryName : libraryName);
}

Value makeEnum(const QString& enumClassName, const QString& libraryName, int32_t value) {
    auto o = Object::create(enumClassName, libraryName, true);
    o->set(QStringLiteral("value__"), Value::fromInt32(value), TypeInfo::primitiveType(PrimitiveType::Int32));
    return Value::fromObject(o);
}

Value makeColor(const QColor& c) {
    auto o = Object::create(QStringLiteral("System.Drawing.Color"), SystemDrawingLibraryName, true);
    o->set(QStringLiteral("name"), Value(), TypeInfo::string());
    o->set(QStringLiteral("value"), Value::fromInt64(static_cast<uint32_t>(c.rgba())), TypeInfo::primitiveType(PrimitiveType::Int64));
    o->set(QStringLiteral("knownColor"), Value::fromInt16(0), TypeInfo::primitiveType(PrimitiveType::Int16));
    o->set(QStringLiteral("state"), Value::fromInt16(c.isValid() ? 2 : 0), TypeInfo::primitiveType(PrimitiveType::Int16));
    if (!c.isValid()) o->set(QStringLiteral("value"), Value::fromInt64(0));
    return Value::fromObject(o);
}

Value makeBitmap(const QByteArray& encodedImage) {
    auto o = Object::create(QStringLiteral("System.Drawing.Bitmap"), SystemDrawingLibraryName);
    o->set(QStringLiteral("Data"), Value::fromBytes(encodedImage), TypeInfo::primitiveArray(PrimitiveType::Byte));
    return Value::fromObject(o);
}

Value makeList(const TypeInfo& elementType, const QString& elementAqn, std::vector<Value> items) {
    const int n = static_cast<int>(items.size());
    ArrayPtr arr;
    TypeInfo itemsType;
    switch (elementType.binaryType) {
    case BinaryType::Primitive:
        arr = Array::createPrimitiveArray(elementType.primitive, std::move(items));
        itemsType = TypeInfo::primitiveArray(elementType.primitive);
        break;
    case BinaryType::String:
        arr = Array::createStringArray(std::move(items));
        itemsType = TypeInfo::stringArray();
        break;
    case BinaryType::Object:
        arr = Array::createObjectArray(std::move(items));
        itemsType = TypeInfo::objectArray();
        break;
    default:
        arr = Array::createTypedArray(elementType, std::move(items));
        itemsType = TypeInfo::classType(elementType.className + QStringLiteral("[]"), elementType.libraryName);
        break;
    }
    auto o = Object::create(QStringLiteral("System.Collections.Generic.List`1[%1]").arg(elementAqn), QString());
    o->set(QStringLiteral("_items"), Value::fromArray(arr), itemsType);
    o->set(QStringLiteral("_size"), Value::fromInt32(n), TypeInfo::primitiveType(PrimitiveType::Int32));
    o->set(QStringLiteral("_version"), Value::fromInt32(n), TypeInfo::primitiveType(PrimitiveType::Int32));
    return Value::fromObject(o);
}

int32_t dictionaryHashSize(int count) {
    static const int32_t primes[] = {3,      7,      11,     17,     23,     29,      37,      47,      59,     71,
                                     89,     107,    131,    163,    197,    239,     293,     353,     431,    521,
                                     631,    761,    919,    1103,   1327,   1597,    1931,    2333,    2801,   3371,
                                     4049,   4861,   5839,   7013,   8419,   10103,   12143,   14591,   17519,  21023,
                                     25229,  30293,  36353,  43627,  52361,  62851,   75431,   90523,   108631, 130363,
                                     156437, 187751, 225307, 270371, 324449, 389357,  467237,  560689,  672827, 807403,
                                     968897, 1162687, 1395263, 1674319, 2009191, 2411033, 2893249, 3471899, 4166287,
                                     4999559, 5999471, 7199369};
    for (int32_t p : primes)
        if (p >= count) return p;
    return count | 1;
}

Value makeDictionary(const TypeInfo& keyType, const QString& keyAqn, const TypeInfo& valueType, const QString& valueAqn,
                     const std::vector<std::pair<Value, Value>>& entries, const Value& comparer) {
    const QString genericArgs = QStringLiteral("[%1,%2]").arg(keyAqn, valueAqn);
    const QString kvpClass = QStringLiteral("System.Collections.Generic.KeyValuePair`2%1").arg(genericArgs);
    std::vector<Value> pairs;
    pairs.reserve(entries.size());
    for (const auto& [k, v] : entries) {
        auto kv = Object::create(kvpClass, QString(), true);
        kv->set(QStringLiteral("key"), k, keyType);
        kv->set(QStringLiteral("value"), v, valueType);
        pairs.push_back(Value::fromObject(kv));
    }
    auto arr = Array::createTypedArray(TypeInfo::systemClass(kvpClass), std::move(pairs));
    auto o = Object::create(QStringLiteral("System.Collections.Generic.Dictionary`2%1").arg(genericArgs), QString());
    o->set(QStringLiteral("Version"), Value::fromInt32(static_cast<int32_t>(entries.size())), TypeInfo::primitiveType(PrimitiveType::Int32));
    {
        TypeInfo comparerType = TypeInfo::object();
        if (auto co = comparer.object()) comparerType = TypeInfo::classType(co->className, co->libraryName);
        o->set(QStringLiteral("Comparer"), comparer, comparerType);
    }
    o->set(QStringLiteral("HashSize"), Value::fromInt32(dictionaryHashSize(static_cast<int>(entries.size()))),
           TypeInfo::primitiveType(PrimitiveType::Int32));
    if (!entries.empty())
        o->set(QStringLiteral("KeyValuePairs"), Value::fromArray(arr), TypeInfo::systemClass(kvpClass + QStringLiteral("[]")));
    return Value::fromObject(o);
}

// ---------------------------------------------------------------------------
// PowerCollections OrderedBag`1 / RedBlackTree`1
// ---------------------------------------------------------------------------
const QString PowerCollectionsLibraryName =
    QStringLiteral("PowerCollections, Version=1.0.2141.24679, Culture=neutral, PublicKeyToken=null");

static void inOrder(const ObjectPtr& node, std::vector<Value>& out, int depth) {
    if (!node || depth > 128) return;
    inOrder(node->getObject(QStringLiteral("left")), out, depth + 1);
    out.push_back(node->get(QStringLiteral("item")));
    inOrder(node->getObject(QStringLiteral("right")), out, depth + 1);
}

std::vector<Value> orderedBagItems(const Value& v) {
    std::vector<Value> r;
    auto o = v.object();
    if (!o) return r;
    ObjectPtr tree = o;
    if (classIs(o, "Wintellect.PowerCollections.OrderedBag`1")) tree = o->getObject(QStringLiteral("tree"));
    if (!tree) return r;
    inOrder(tree->getObject(QStringLiteral("root")), r, 0);
    return r;
}

Value makeObjectEqualityComparer(const QString& keyAqn) {
    return Value::fromObject(Object::create(QStringLiteral("System.Collections.Generic.ObjectEqualityComparer`1[%1]").arg(keyAqn), QString()));
}

namespace {
struct RbBuilder {
    const std::vector<Value>& items;
    QString nodeClass;
    QString library;
    TypeInfo nodeType;
    TypeInfo itemType;
    int maxDepth;

    // Balanced tree from items[lo, hi); nodes on the deepest level are red, all others black.
    ObjectPtr build(int lo, int hi, int depth) const {
        if (lo >= hi) return nullptr;
        const int mid = lo + (hi - lo) / 2;
        auto node = Object::create(nodeClass, library);
        node->set(QStringLiteral("left"), Value::fromObject(build(lo, mid, depth + 1)), nodeType);
        node->set(QStringLiteral("right"), Value::fromObject(build(mid + 1, hi, depth + 1)), nodeType);
        node->set(QStringLiteral("item"), items[static_cast<size_t>(mid)], itemType);
        uint32_t count = static_cast<uint32_t>(hi - lo);
        if (depth == maxDepth && depth > 1) count |= 0x80000000u;  // red
        node->set(QStringLiteral("count"), Value::fromUInt(count, PrimitiveType::UInt32), TypeInfo::primitiveType(PrimitiveType::UInt32));
        return node;
    }
};

int treeDepth(int n) {  // number of levels of a middle-split tree with n nodes
    int d = 0;
    while (n > 0) {
        ++d;
        n /= 2;
    }
    return d;
}
}  // namespace

Value makeOrderedBag(const TypeInfo& itemType, const QString& itemAqn, const std::vector<Value>& sortedItems,
                     const QString& powerCollectionsLibrary) {
    const QString generic = QStringLiteral("[%1]").arg(itemAqn);
    const QString comparerClass = QStringLiteral("System.Collections.Generic.GenericComparer`1") + generic;
    const QString nodeClass = QStringLiteral("Wintellect.PowerCollections.RedBlackTree`1+Node") + generic;
    const QString treeClass = QStringLiteral("Wintellect.PowerCollections.RedBlackTree`1") + generic;
    const QString bagClass = QStringLiteral("Wintellect.PowerCollections.OrderedBag`1") + generic;
    const TypeInfo nodeType = TypeInfo::userClass(nodeClass, powerCollectionsLibrary);

    auto comparer = Object::create(comparerClass, QString());
    const int n = static_cast<int>(sortedItems.size());
    RbBuilder b{sortedItems, nodeClass, powerCollectionsLibrary, nodeType, itemType, treeDepth(n)};

    auto tree = Object::create(treeClass, powerCollectionsLibrary);
    tree->set(QStringLiteral("comparer"), Value::fromObject(comparer), TypeInfo::systemClass(comparerClass));
    tree->set(QStringLiteral("root"), Value::fromObject(b.build(0, n, 1)), nodeType);
    tree->set(QStringLiteral("count"), Value::fromInt32(n), TypeInfo::primitiveType(PrimitiveType::Int32));
    tree->set(QStringLiteral("changeStamp"), Value::fromInt32(n), TypeInfo::primitiveType(PrimitiveType::Int32));
    tree->set(QStringLiteral("stack"), Value(), TypeInfo::userClass(nodeClass + QStringLiteral("[]"), powerCollectionsLibrary));

    auto bag = Object::create(bagClass, powerCollectionsLibrary);
    bag->set(QStringLiteral("comparer"), Value::fromObject(comparer), TypeInfo::systemClass(comparerClass));
    bag->set(QStringLiteral("tree"), Value::fromObject(tree), TypeInfo::userClass(treeClass, powerCollectionsLibrary));
    return Value::fromObject(bag);
}

}  // namespace fr::io::nrbf
