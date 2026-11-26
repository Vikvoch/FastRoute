// FastRoute - generic MS-NRBF (.NET BinaryFormatter) object graph.
//
// QuickRoute .qrt documents are BinaryFormatter streams. This header defines a
// generic, lossless in-memory representation of such a stream:
//
//   * Value  - a member / array element: null, primitive, string, byte[], object or array.
//   * Object - a class instance (class name, library name, ordered members with type info).
//   * Array  - any array record (single primitive/object/string or BinaryArray incl.
//              jagged / rectangular / offset arrays), items stored flattened row-major.
//
// Objects and arrays are held by shared_ptr, so shared references in the stream
// (MemberReference) become shared nodes in the graph (cycles are possible in
// theory; QuickRoute documents have none).
//
// The reader (NrbfReader.h) builds this graph, the writer (NrbfWriter.h) serialises
// it back so that .NET BinaryFormatter accepts it. Convenience helpers understand the
// common .NET framework shapes: List`1, Dictionary`2, Nullable`1, enums (value__),
// System.Drawing.Color, System.Drawing.Bitmap. See docs/qrt-format.md.
#pragma once

#include "core/Foundation.h"

#include <QByteArray>
#include <QColor>
#include <QString>

#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

namespace fr::io::nrbf {

// [MS-NRBF] 2.1.2.3 PrimitiveTypeEnumeration
enum class PrimitiveType : uint8_t {
    None = 0,
    Boolean = 1,
    Byte = 2,
    Char = 3,
    Decimal = 5,
    Double = 6,
    Int16 = 7,
    Int32 = 8,
    Int64 = 9,
    SByte = 10,
    Single = 11,
    TimeSpan = 12,
    DateTime = 13,
    UInt16 = 14,
    UInt32 = 15,
    UInt64 = 16,
    Null = 17,
    String = 18
};
QString toString(PrimitiveType t);

// [MS-NRBF] 2.1.2.2 BinaryTypeEnumeration
enum class BinaryType : uint8_t {
    Primitive = 0,
    String = 1,
    Object = 2,
    SystemClass = 3,
    Class = 4,
    ObjectArray = 5,
    StringArray = 6,
    PrimitiveArray = 7
};
QString toString(BinaryType t);

// [MS-NRBF] 2.4.1.1 BinaryArrayTypeEnumeration
enum class BinaryArrayType : uint8_t {
    Single = 0,
    Jagged = 1,
    Rectangular = 2,
    SingleOffset = 3,
    JaggedOffset = 4,
    RectangularOffset = 5
};

// Declared type of a class member or of array elements (BinaryTypeEnum + AdditionalInfo).
struct TypeInfo {
    BinaryType binaryType = BinaryType::Object;
    PrimitiveType primitive = PrimitiveType::None;  // Primitive / PrimitiveArray
    QString className;                              // SystemClass / Class
    QString libraryName;                            // Class only

    static TypeInfo primitiveType(PrimitiveType p) { return {BinaryType::Primitive, p, {}, {}}; }
    static TypeInfo string() { return {BinaryType::String, PrimitiveType::None, {}, {}}; }
    static TypeInfo object() { return {BinaryType::Object, PrimitiveType::None, {}, {}}; }
    static TypeInfo systemClass(const QString& name) { return {BinaryType::SystemClass, PrimitiveType::None, name, {}}; }
    static TypeInfo userClass(const QString& name, const QString& library) { return {BinaryType::Class, PrimitiveType::None, name, library}; }
    static TypeInfo objectArray() { return {BinaryType::ObjectArray, PrimitiveType::None, {}, {}}; }
    static TypeInfo stringArray() { return {BinaryType::StringArray, PrimitiveType::None, {}, {}}; }
    static TypeInfo primitiveArray(PrimitiveType p) { return {BinaryType::PrimitiveArray, p, {}, {}}; }
    // SystemClass when library is empty, else Class.
    static TypeInfo classType(const QString& name, const QString& library) {
        return library.isEmpty() ? systemClass(name) : userClass(name, library);
    }

    bool operator==(const TypeInfo& o) const {
        return binaryType == o.binaryType && primitive == o.primitive && className == o.className && libraryName == o.libraryName;
    }
    QString toString() const;
};

struct Object;
struct Array;
using ObjectPtr = std::shared_ptr<Object>;
using ArrayPtr = std::shared_ptr<Array>;

// ---------------------------------------------------------------------------
// Value
// ---------------------------------------------------------------------------
class Value {
public:
    enum class Kind : uint8_t {
        Null,
        Bool,
        Int,       // SByte/Int16/Int32/Int64 (primitiveType() tells which)
        UInt,      // Byte/UInt16/UInt32/UInt64
        Double,    // Double/Single
        Char,      // stored as QString (one UTF-16 code point)
        String,    // System.String
        Decimal,   // stored as its invariant string representation
        DateTime,  // raw 64-bit .NET dateData (ticks | kind << 62)
        TimeSpan,  // ticks
        Bytes,     // byte[] (ArraySinglePrimitive of Byte)
        Object,
        Array
    };

    Value() = default;  // null

    static Value null() { return Value(); }
    static Value fromBool(bool v);
    static Value fromInt(int64_t v, PrimitiveType p = PrimitiveType::Int32);
    static Value fromInt32(int32_t v) { return fromInt(v, PrimitiveType::Int32); }
    static Value fromInt64(int64_t v) { return fromInt(v, PrimitiveType::Int64); }
    static Value fromInt16(int16_t v) { return fromInt(v, PrimitiveType::Int16); }
    static Value fromUInt(uint64_t v, PrimitiveType p = PrimitiveType::UInt32);
    static Value fromByte(uint8_t v) { return fromUInt(v, PrimitiveType::Byte); }
    static Value fromDouble(double v);
    static Value fromSingle(float v);
    static Value fromChar(QChar c);
    static Value fromString(const QString& s);
    static Value fromDecimal(const QString& invariantText);
    static Value fromDateTimeRaw(uint64_t dateData);
    static Value fromDateTime(const DateTime& dt) { return fromDateTimeRaw(dt.toBinaryRaw()); }
    static Value fromTimeSpanTicks(int64_t ticks);
    static Value fromTimeSpan(const TimeSpan& ts) { return fromTimeSpanTicks(ts.ticks()); }
    static Value fromBytes(const QByteArray& bytes);
    static Value fromObject(ObjectPtr o);
    static Value fromArray(ArrayPtr a);
    // Creates a primitive value of the given NRBF primitive type from a double/int (helper for writers).
    static Value fromPrimitive(PrimitiveType p, int64_t integral);

    Kind kind() const { return kind_; }
    PrimitiveType primitiveType() const { return prim_; }

    bool isNull() const { return kind_ == Kind::Null; }
    bool isPrimitive() const;  // Bool, Int, UInt, Double, Char, Decimal, DateTime, TimeSpan
    bool isNumeric() const { return kind_ == Kind::Int || kind_ == Kind::UInt || kind_ == Kind::Double || kind_ == Kind::Decimal; }
    bool isString() const { return kind_ == Kind::String; }
    bool isObject() const { return kind_ == Kind::Object; }
    bool isArray() const { return kind_ == Kind::Array; }
    bool isBytes() const { return kind_ == Kind::Bytes; }

    // Lenient conversions (numeric kinds convert into each other; null -> default).
    bool toBool() const;
    int64_t toInt64() const;
    int toInt() const { return static_cast<int>(toInt64()); }
    uint64_t toUInt64() const;
    double toDouble() const;
    QString toString() const;           // String/Char/Decimal text; null -> null QString
    uint64_t dateTimeRaw() const;
    DateTime toDateTime() const { return DateTime::fromBinaryRaw(dateTimeRaw()); }
    TimeSpan toTimeSpan() const;
    QByteArray toBytes() const;         // Bytes, or a primitive Byte/SByte Array
    ObjectPtr object() const;           // nullptr unless Object
    ArrayPtr array() const;             // nullptr unless Array

    // Class name of an Object value (empty otherwise).
    QString className() const;

    // Human readable one-line representation (for dumps / debugging).
    QString debugString() const;

private:
    Kind kind_ = Kind::Null;
    PrimitiveType prim_ = PrimitiveType::Null;
    std::variant<std::monostate, bool, int64_t, uint64_t, double, QString, QByteArray, ObjectPtr, ArrayPtr> data_;
};

// ---------------------------------------------------------------------------
// Object
// ---------------------------------------------------------------------------
struct Member {
    QString name;
    Value value;
    // Declared member type. nullopt for objects read from ClassWithMembers /
    // SystemClassWithMembers records (no type information) or created without one;
    // the writer then infers the type from the value.
    std::optional<TypeInfo> type;
};

struct Object {
    QString className;
    QString libraryName;  // empty for system (mscorlib) classes
    std::vector<Member> members;
    // True when the object was serialised inline (value types / structs: Color,
    // KeyValuePair, Nullable, enums, user structs). The writer writes such objects
    // inline instead of as a MemberReference + top-level record. New objects for
    // .NET value types must set this.
    bool isValueType = false;

    Object() = default;
    Object(QString cls, QString lib, bool valueType = false)
        : className(std::move(cls)), libraryName(std::move(lib)), isValueType(valueType) {}
    static ObjectPtr create(const QString& cls, const QString& lib = {}, bool valueType = false) {
        return std::make_shared<Object>(cls, lib, valueType);
    }

    bool isSystemClass() const { return libraryName.isEmpty(); }
    // Class name without generic arguments / namespace: "System.Collections.Generic.List`1[[...]]" -> "List`1".
    QString shortClassName() const;

    // ---- member access ------------------------------------------------------
    const Value* member(const QString& name) const;  // nullptr if absent
    Value* member(const QString& name);
    bool has(const QString& name) const { return member(name) != nullptr; }
    // Member value or a null Value if absent.
    const Value& get(const QString& name) const;

    // Adds (or replaces) a member.
    Object& set(const QString& name, const Value& v, std::optional<TypeInfo> type = std::nullopt);

    // Typed getters. All are lenient: missing / null members yield `def`.
    bool getBool(const QString& name, bool def = false) const;
    int getInt(const QString& name, int def = 0) const;
    int64_t getInt64(const QString& name, int64_t def = 0) const;
    double getDouble(const QString& name, double def = 0.0) const;
    QString getString(const QString& name, const QString& def = {}) const;
    DateTime getDateTime(const QString& name, const DateTime& def = DateTime()) const;
    TimeSpan getTimeSpan(const QString& name, const TimeSpan& def = TimeSpan()) const;
    QByteArray getBytes(const QString& name) const;
    ObjectPtr getObject(const QString& name) const;
    ArrayPtr getArray(const QString& name) const;
    // Enum member (boxed enum object with "value__", or plain integer).
    int64_t getEnum(const QString& name, int64_t def = 0) const;
    // Nullable`1 member -> inner value or nullopt.
    std::optional<double> getNullableDouble(const QString& name) const;
    std::optional<int64_t> getNullableInt(const QString& name) const;
    std::optional<bool> getNullableBool(const QString& name) const;
    // List`1 / array member -> its items (empty if null).
    std::vector<Value> getList(const QString& name) const;
    // Dictionary`2 member -> (key, value) pairs in serialised order.
    std::vector<std::pair<Value, Value>> getDictionary(const QString& name) const;
    // System.Drawing.Color member.
    QColor getColor(const QString& name, const QColor& def = QColor()) const;
    // System.Drawing.Bitmap / Image member -> encoded image bytes (PNG for BinaryFormatter).
    QByteArray getBitmapData(const QString& name) const;
};

// ---------------------------------------------------------------------------
// Array
// ---------------------------------------------------------------------------
struct Array {
    enum class RecordKind : uint8_t { SinglePrimitive, SingleObject, SingleString, BinaryArray };

    RecordKind recordKind = RecordKind::SingleObject;
    BinaryArrayType arrayType = BinaryArrayType::Single;  // BinaryArray only
    std::vector<int32_t> lengths;      // one per rank (rank 1 for single arrays)
    std::vector<int32_t> lowerBounds;  // empty unless *Offset array types
    TypeInfo elementType = TypeInfo::object();
    std::vector<Value> items;          // flattened, row-major

    int rank() const { return static_cast<int>(lengths.size()); }
    size_t size() const { return items.size(); }

    // Factories for new arrays (single-dimensional, zero based).
    static ArrayPtr createObjectArray(std::vector<Value> items = {});                       // object[]
    static ArrayPtr createStringArray(std::vector<Value> items = {});                       // string[]
    static ArrayPtr createPrimitiveArray(PrimitiveType p, std::vector<Value> items = {});   // e.g. double[]
    // T[] for a class / struct element type (BinaryArray, Single).
    static ArrayPtr createTypedArray(const TypeInfo& elementType, std::vector<Value> items = {});
    // Updates lengths after items were modified (rank 1 only).
    void syncLength() { lengths = {static_cast<int32_t>(items.size())}; }
};

// ---------------------------------------------------------------------------
// Helpers for common .NET framework shapes
// ---------------------------------------------------------------------------
// Items of a List`1 (respects _size), a PowerCollections OrderedBag`1, an array, or a byte[]
// (as Byte values). Null -> empty.
std::vector<Value> listItems(const Value& v);
// Wintellect.PowerCollections.OrderedBag`1 {comparer, tree} / RedBlackTree`1 {comparer, root, count,
// changeStamp, stack} -> items in sorted (in-order) sequence.
std::vector<Value> orderedBagItems(const Value& v);
// Entries of a Dictionary`2 ("KeyValuePairs" array of KeyValuePair`2 {key, value}). Null -> empty.
std::vector<std::pair<Value, Value>> dictionaryEntries(const Value& v);
// Nullable`1 serialised as an object {hasValue, value} -> inner value or null; other values unchanged.
Value unwrapNullable(const Value& v);
// Boxed enum object {value__} -> integer; plain integers returned as is.
int64_t enumValue(const Value& v, int64_t def = 0);
// System.Drawing.Color {name, value, knownColor, state} -> QColor (invalid QColor for null / Color.Empty).
QColor colorFromValue(const Value& v);
// System.Drawing.Bitmap {Data: byte[]} -> encoded image bytes.
QByteArray bitmapData(const Value& v);

// .NET KnownColor enum value -> ARGB (system colours use the Windows defaults). 0 if unknown.
uint32_t knownColorArgb(int knownColor);

// Builders (for the NRBF writer side of the document mapping).
// Generic argument text for a type: "[[QuickRoute.BusinessEntities.Session, QuickRoute.BusinessEntities, Version=..., Culture=neutral, PublicKeyToken=null]]"
QString assemblyQualifiedName(const QString& typeName, const QString& libraryName);
// mscorlib full name used for system generic arguments. QuickRoute 2.4 ran on CLR 2.0, so documents
// reference "Version=2.0.0.0" (CLR 4 accepts those through unification; CLR 2 would reject 4.0.0.0).
extern const QString MscorlibLibraryName;
extern const QString SystemDrawingLibraryName;
// Enum (struct, inline): {value__: Int32}.
Value makeEnum(const QString& enumClassName, const QString& libraryName, int32_t value);
// System.Drawing.Color (struct, inline) with an ARGB value (state = 2).
Value makeColor(const QColor& c);
// System.Drawing.Bitmap holding PNG/JPEG bytes.
Value makeBitmap(const QByteArray& encodedImage);
// Nullable`1[[innerType]] as a member value: .NET serialises a Nullable field as the boxed inner value
// (or null) - this simply returns `inner` and exists for readability.
inline Value makeNullable(const Value& inner) { return inner; }
// List`1 with element type `elementType` (TypeInfo of T) and the given items.
// `elementAssemblyQualifiedName` is the generic argument text (see assemblyQualifiedName()).
Value makeList(const TypeInfo& elementType, const QString& elementAssemblyQualifiedName, std::vector<Value> items);
// Dictionary`2 {Version, Comparer, HashSize, KeyValuePairs}. `comparer` is the comparer object
// (e.g. from an existing document or makeEnumComparer()). Pass key/value types as TypeInfo and
// their assembly qualified names.
Value makeDictionary(const TypeInfo& keyType, const QString& keyAqn, const TypeInfo& valueType, const QString& valueAqn,
                     const std::vector<std::pair<Value, Value>>& entries, const Value& comparer);
// The prime used by Dictionary`2 for a given count (HashSize).
int32_t dictionaryHashSize(int count);
// Comparer object for Dictionary`2 with enum (or other) keys as written by .NET 2.0:
// System.Collections.Generic.ObjectEqualityComparer`1[[key]] (system class without members).
Value makeObjectEqualityComparer(const QString& keyAqn);

// PowerCollections library name as referenced by QuickRoute 2.4 documents.
extern const QString PowerCollectionsLibraryName;
// Builds Wintellect.PowerCollections.OrderedBag`1[[T]] holding `sortedItems` (must already be in
// comparer order) as a valid, balanced red-black tree (Node.count = subtree size, high bit = red).
// `itemType` is the declared type of Node.item (TypeInfo::userClass(T, library)), `itemAqn` the
// generic argument text "[T, library]" (see assemblyQualifiedName()).
Value makeOrderedBag(const TypeInfo& itemType, const QString& itemAqn, const std::vector<Value>& sortedItems,
                     const QString& powerCollectionsLibrary = PowerCollectionsLibraryName);

}  // namespace fr::io::nrbf
