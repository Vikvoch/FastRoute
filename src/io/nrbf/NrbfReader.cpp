#include "io/nrbf/NrbfReader.h"

#include <cstring>
#include <unordered_map>

namespace fr::io::nrbf {

namespace {

// [MS-NRBF] 2.1.2.1 RecordTypeEnumeration
enum RecordType : uint8_t {
    SerializedStreamHeader = 0,
    ClassWithId = 1,
    SystemClassWithMembers = 2,
    ClassWithMembers = 3,
    SystemClassWithMembersAndTypes = 4,
    ClassWithMembersAndTypes = 5,
    BinaryObjectString = 6,
    BinaryArrayRecord = 7,
    MemberPrimitiveTyped = 8,
    MemberReference = 9,
    ObjectNull = 10,
    MessageEnd = 11,
    BinaryLibrary = 12,
    ObjectNullMultiple256 = 13,
    ObjectNullMultiple = 14,
    ArraySinglePrimitive = 15,
    ArraySingleObject = 16,
    ArraySingleString = 17,
    MethodCall = 21,
    MethodReturn = 22
};

struct ClassMeta {
    QString name;
    QString library;
    std::vector<QString> memberNames;
    std::vector<TypeInfo> memberTypes;  // empty when the record had no type info
    bool hasTypes = false;
};
using ClassMetaPtr = std::shared_ptr<ClassMeta>;

class Parser {
public:
    explicit Parser(const QByteArray& data)
        : begin_(reinterpret_cast<const uint8_t*>(data.constData())), p_(begin_), end_(begin_ + data.size()) {}

    Value parse() {
        if (u8() != SerializedStreamHeader) fail(QStringLiteral("missing SerializationHeader record"));
        const int32_t rootId = i32();
        i32();  // headerId
        const int32_t major = i32();
        i32();  // minor
        if (major != 1) fail(QStringLiteral("unsupported NRBF major version %1").arg(major));

        for (;;) {
            Value top;
            int nulls = 0;
            const RecordResult r = readRecord(&top, nulls, true);
            if (r == RecordResult::End) break;
        }
        for (const auto& f : fixups_) {
            auto it = objects_.find(f.id);
            if (it == objects_.end()) fail(QStringLiteral("unresolved object reference %1").arg(f.id));
            *f.slot = it->second;
        }
        auto it = objects_.find(rootId);
        if (it == objects_.end()) fail(QStringLiteral("root object %1 not found").arg(rootId));
        return it->second;
    }

private:
    enum class RecordResult { Value, Nulls, End };

    struct Fixup {
        Value* slot;
        int32_t id;
    };

    [[noreturn]] void fail(const QString& msg) const {
        throw fr::Exception(QStringLiteral("Invalid .NET binary stream at offset %1: %2").arg(p_ - begin_).arg(msg));
    }

    void need(size_t n) const {
        if (static_cast<size_t>(end_ - p_) < n) fail(QStringLiteral("unexpected end of stream"));
    }

    template <typename T>
    T raw() {
        need(sizeof(T));
        T v;
        std::memcpy(&v, p_, sizeof(T));  // little-endian host (x86/x64/ARM64)
        p_ += sizeof(T);
        return v;
    }
    uint8_t u8() { return raw<uint8_t>(); }
    int32_t i32() { return raw<int32_t>(); }

    QString lps() {
        uint32_t len = 0;
        int shift = 0;
        for (int i = 0; i < 5; ++i) {
            const uint8_t b = u8();
            len |= static_cast<uint32_t>(b & 0x7F) << shift;
            if (!(b & 0x80)) break;
            shift += 7;
            if (i == 4) fail(QStringLiteral("invalid string length"));
        }
        need(len);
        QString s = QString::fromUtf8(reinterpret_cast<const char*>(p_), static_cast<qsizetype>(len));
        p_ += len;
        return s;
    }

    QChar utf8Char() {
        need(1);
        const uint8_t b = *p_;
        int n = 1;
        if (b >= 0xF0) n = 4;
        else if (b >= 0xE0) n = 3;
        else if (b >= 0xC0) n = 2;
        need(static_cast<size_t>(n));
        const QString s = QString::fromUtf8(reinterpret_cast<const char*>(p_), n);
        p_ += n;
        return s.isEmpty() ? QChar() : s.at(0);
    }

    Value primitive(PrimitiveType t) {
        switch (t) {
        case PrimitiveType::Boolean: return Value::fromBool(u8() != 0);
        case PrimitiveType::Byte: return Value::fromUInt(u8(), t);
        case PrimitiveType::SByte: return Value::fromInt(raw<int8_t>(), t);
        case PrimitiveType::Char: return Value::fromChar(utf8Char());
        case PrimitiveType::Decimal: return Value::fromDecimal(lps());
        case PrimitiveType::Double: return Value::fromDouble(raw<double>());
        case PrimitiveType::Single: return Value::fromSingle(raw<float>());
        case PrimitiveType::Int16: return Value::fromInt(raw<int16_t>(), t);
        case PrimitiveType::Int32: return Value::fromInt(raw<int32_t>(), t);
        case PrimitiveType::Int64: return Value::fromInt(raw<int64_t>(), t);
        case PrimitiveType::UInt16: return Value::fromUInt(raw<uint16_t>(), t);
        case PrimitiveType::UInt32: return Value::fromUInt(raw<uint32_t>(), t);
        case PrimitiveType::UInt64: return Value::fromUInt(raw<uint64_t>(), t);
        case PrimitiveType::TimeSpan: return Value::fromTimeSpanTicks(raw<int64_t>());
        case PrimitiveType::DateTime: return Value::fromDateTimeRaw(raw<uint64_t>());
        case PrimitiveType::Null: return Value();
        case PrimitiveType::String: return Value::fromString(lps());
        default: fail(QStringLiteral("invalid primitive type %1").arg(static_cast<int>(t)));
        }
    }

    PrimitiveType primitiveTypeByte() {
        const uint8_t b = u8();
        if (b == 0 || b == 4 || b > 18) fail(QStringLiteral("invalid primitive type %1").arg(b));
        return static_cast<PrimitiveType>(b);
    }

    QString libraryName(int32_t id) {
        auto it = libraries_.find(id);
        if (it == libraries_.end()) fail(QStringLiteral("unknown library id %1").arg(id));
        return it->second;
    }

    // AdditionalInfo for one BinaryTypeEnum entry.
    TypeInfo additionalInfo(BinaryType bt) {
        TypeInfo ti;
        ti.binaryType = bt;
        switch (bt) {
        case BinaryType::Primitive:
        case BinaryType::PrimitiveArray: ti.primitive = primitiveTypeByte(); break;
        case BinaryType::SystemClass: ti.className = lps(); break;
        case BinaryType::Class:
            ti.className = lps();
            ti.libraryName = libraryName(i32());
            break;
        case BinaryType::String:
        case BinaryType::Object:
        case BinaryType::ObjectArray:
        case BinaryType::StringArray: break;
        default: fail(QStringLiteral("invalid binary type %1").arg(static_cast<int>(bt)));
        }
        return ti;
    }

    BinaryType binaryTypeByte() {
        const uint8_t b = u8();
        if (b > 7) fail(QStringLiteral("invalid binary type %1").arg(b));
        return static_cast<BinaryType>(b);
    }

    void registerObject(int32_t id, const Value& v) {
        if (id == 0) return;
        objects_[id] = v;
    }

    // Reads a ClassInfo structure (ObjectId, Name, MemberCount, MemberNames).
    ClassMetaPtr classInfo(int32_t& objectId) {
        objectId = i32();
        auto meta = std::make_shared<ClassMeta>();
        meta->name = lps();
        const int32_t count = i32();
        if (count < 0 || count > 1 << 20) fail(QStringLiteral("invalid member count"));
        meta->memberNames.reserve(static_cast<size_t>(count));
        for (int32_t i = 0; i < count; ++i) meta->memberNames.push_back(lps());
        return meta;
    }

    void memberTypeInfo(ClassMeta& meta) {
        const size_t n = meta.memberNames.size();
        std::vector<BinaryType> bts(n);
        for (size_t i = 0; i < n; ++i) bts[i] = binaryTypeByte();
        meta.memberTypes.reserve(n);
        for (size_t i = 0; i < n; ++i) meta.memberTypes.push_back(additionalInfo(bts[i]));
        meta.hasTypes = true;
    }

    // Reads the member values of an object described by `meta`.
    ObjectPtr objectWithValues(int32_t objectId, const ClassMetaPtr& meta, bool inlined) {
        auto obj = std::make_shared<Object>(meta->name, meta->library, inlined);
        registerObject(objectId, Value::fromObject(obj));
        metas_[objectId] = meta;
        const size_t n = meta->memberNames.size();
        obj->members.resize(n);
        for (size_t i = 0; i < n; ++i) {
            obj->members[i].name = meta->memberNames[i];
            if (meta->hasTypes) obj->members[i].type = meta->memberTypes[i];
        }
        size_t i = 0;
        while (i < n) {
            if (meta->hasTypes && meta->memberTypes[i].binaryType == BinaryType::Primitive) {
                obj->members[i].value = primitive(meta->memberTypes[i].primitive);
                ++i;
                continue;
            }
            int nulls = 0;
            const RecordResult r = readRecord(&obj->members[i].value, nulls, false);
            if (r == RecordResult::End) fail(QStringLiteral("unexpected MessageEnd inside object"));
            if (r == RecordResult::Nulls) i += static_cast<size_t>(std::max(nulls, 1));
            else ++i;
        }
        return obj;
    }

    void readElements(Array& arr, size_t total) {
        arr.items.resize(total);
        if (arr.elementType.binaryType == BinaryType::Primitive) {
            for (size_t i = 0; i < total; ++i) arr.items[i] = primitive(arr.elementType.primitive);
            return;
        }
        size_t i = 0;
        while (i < total) {
            int nulls = 0;
            const RecordResult r = readRecord(&arr.items[i], nulls, false);
            if (r == RecordResult::End) fail(QStringLiteral("unexpected MessageEnd inside array"));
            if (r == RecordResult::Nulls) {
                if (nulls <= 0 || i + static_cast<size_t>(nulls) > total) fail(QStringLiteral("invalid null count"));
                i += static_cast<size_t>(nulls);
            } else {
                ++i;
            }
        }
    }

    // Reads one record into *slot. Library records are consumed transparently.
    RecordResult readRecord(Value* slot, int& nulls, bool topLevel) {
        for (;;) {
            const uint8_t type = u8();
            switch (type) {
            case BinaryLibrary: {
                const int32_t id = i32();
                libraries_[id] = lps();
                continue;
            }
            case MessageEnd:
                if (!topLevel) fail(QStringLiteral("unexpected MessageEnd"));
                return RecordResult::End;
            case ClassWithMembersAndTypes: {
                int32_t id;
                auto meta = classInfo(id);
                memberTypeInfo(*meta);
                meta->library = libraryName(i32());
                *slot = Value::fromObject(objectWithValues(id, meta, !topLevel));
                return RecordResult::Value;
            }
            case SystemClassWithMembersAndTypes: {
                int32_t id;
                auto meta = classInfo(id);
                memberTypeInfo(*meta);
                *slot = Value::fromObject(objectWithValues(id, meta, !topLevel));
                return RecordResult::Value;
            }
            case ClassWithMembers: {
                int32_t id;
                auto meta = classInfo(id);
                meta->library = libraryName(i32());
                *slot = Value::fromObject(objectWithValues(id, meta, !topLevel));
                return RecordResult::Value;
            }
            case SystemClassWithMembers: {
                int32_t id;
                auto meta = classInfo(id);
                *slot = Value::fromObject(objectWithValues(id, meta, !topLevel));
                return RecordResult::Value;
            }
            case ClassWithId: {
                const int32_t id = i32();
                const int32_t metadataId = i32();
                auto it = metas_.find(metadataId);
                if (it == metas_.end()) fail(QStringLiteral("unknown metadata id %1").arg(metadataId));
                *slot = Value::fromObject(objectWithValues(id, it->second, !topLevel));
                return RecordResult::Value;
            }
            case BinaryObjectString: {
                const int32_t id = i32();
                *slot = Value::fromString(lps());
                if (slot->isNull()) *slot = Value::fromString(QStringLiteral(""));
                registerObject(id, *slot);
                return RecordResult::Value;
            }
            case MemberPrimitiveTyped: {
                const PrimitiveType pt = primitiveTypeByte();
                *slot = primitive(pt);
                return RecordResult::Value;
            }
            case MemberReference: {
                const int32_t id = i32();
                auto it = objects_.find(id);
                if (it != objects_.end()) *slot = it->second;
                else if (!topLevel) fixups_.push_back({slot, id});
                return RecordResult::Value;
            }
            case ObjectNull: *slot = Value(); return RecordResult::Value;
            case ObjectNullMultiple256: nulls = u8(); return RecordResult::Nulls;
            case ObjectNullMultiple: nulls = i32(); return RecordResult::Nulls;
            case ArraySinglePrimitive: {
                const int32_t id = i32();
                const int32_t len = i32();
                if (len < 0) fail(QStringLiteral("negative array length"));
                const PrimitiveType pt = primitiveTypeByte();
                if (pt == PrimitiveType::Byte) {
                    need(static_cast<size_t>(len));
                    *slot = Value::fromBytes(QByteArray(reinterpret_cast<const char*>(p_), len));
                    p_ += len;
                } else {
                    auto arr = std::make_shared<Array>();
                    arr->recordKind = Array::RecordKind::SinglePrimitive;
                    arr->lengths = {len};
                    arr->elementType = TypeInfo::primitiveType(pt);
                    readElements(*arr, static_cast<size_t>(len));
                    *slot = Value::fromArray(arr);
                }
                registerObject(id, *slot);
                return RecordResult::Value;
            }
            case ArraySingleObject:
            case ArraySingleString: {
                const int32_t id = i32();
                const int32_t len = i32();
                if (len < 0) fail(QStringLiteral("negative array length"));
                auto arr = std::make_shared<Array>();
                arr->recordKind = type == ArraySingleObject ? Array::RecordKind::SingleObject : Array::RecordKind::SingleString;
                arr->lengths = {len};
                arr->elementType = type == ArraySingleObject ? TypeInfo::object() : TypeInfo::string();
                *slot = Value::fromArray(arr);
                registerObject(id, *slot);
                readElements(*arr, static_cast<size_t>(len));
                return RecordResult::Value;
            }
            case BinaryArrayRecord: {
                const int32_t id = i32();
                auto arr = std::make_shared<Array>();
                arr->recordKind = Array::RecordKind::BinaryArray;
                const uint8_t at = u8();
                if (at > 5) fail(QStringLiteral("invalid binary array type %1").arg(at));
                arr->arrayType = static_cast<BinaryArrayType>(at);
                const int32_t rank = i32();
                if (rank < 1 || rank > 32) fail(QStringLiteral("invalid array rank %1").arg(rank));
                size_t total = 1;
                for (int32_t r = 0; r < rank; ++r) {
                    const int32_t l = i32();
                    if (l < 0) fail(QStringLiteral("negative array length"));
                    arr->lengths.push_back(l);
                    total *= static_cast<size_t>(l);
                }
                if (total > static_cast<size_t>(end_ - p_) * 8 + 1024) fail(QStringLiteral("array too large"));
                if (arr->arrayType == BinaryArrayType::SingleOffset || arr->arrayType == BinaryArrayType::JaggedOffset ||
                    arr->arrayType == BinaryArrayType::RectangularOffset) {
                    for (int32_t r = 0; r < rank; ++r) arr->lowerBounds.push_back(i32());
                }
                arr->elementType = additionalInfo(binaryTypeByte());
                *slot = Value::fromArray(arr);
                registerObject(id, *slot);
                readElements(*arr, total);
                return RecordResult::Value;
            }
            case MethodCall:
            case MethodReturn: fail(QStringLiteral("remoting method records are not supported"));
            default: fail(QStringLiteral("unknown record type %1").arg(type));
            }
        }
    }

    const uint8_t* begin_;
    const uint8_t* p_;
    const uint8_t* end_;
    std::unordered_map<int32_t, Value> objects_;
    std::unordered_map<int32_t, ClassMetaPtr> metas_;
    std::unordered_map<int32_t, QString> libraries_;
    std::vector<Fixup> fixups_;
};

}  // namespace

Value readBytes(const QByteArray& bytes) {
    Parser parser(bytes);
    return parser.parse();
}

Value readStream(QIODevice& device) {
    if (!device.isOpen() && !device.open(QIODevice::ReadOnly))
        throw fr::Exception(QStringLiteral("Cannot open stream: %1").arg(device.errorString()));
    return readBytes(device.readAll());
}

bool hasQuickRouteHeader(const QByteArray& bytes) {
    static const char header[16] = {0, 1, 0, 0, 0, '\xFF', '\xFF', '\xFF', '\xFF', 1, 0, 0, 0, 0, 0, 0};
    return bytes.size() >= 16 && std::memcmp(bytes.constData(), header, 16) == 0;
}

}  // namespace fr::io::nrbf
