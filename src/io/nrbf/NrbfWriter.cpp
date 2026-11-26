#include "io/nrbf/NrbfWriter.h"

#include <QHash>

#include <cstring>
#include <deque>
#include <unordered_map>

namespace fr::io::nrbf {

TypeInfo inferType(const Value& v) {
    switch (v.kind()) {
    case Value::Kind::Null: return TypeInfo::object();
    case Value::Kind::Bool:
    case Value::Kind::Int:
    case Value::Kind::UInt:
    case Value::Kind::Double:
    case Value::Kind::Char:
    case Value::Kind::Decimal:
    case Value::Kind::DateTime:
    case Value::Kind::TimeSpan: return TypeInfo::primitiveType(v.primitiveType());
    case Value::Kind::String: return TypeInfo::string();
    case Value::Kind::Bytes: return TypeInfo::primitiveArray(PrimitiveType::Byte);
    case Value::Kind::Array: {
        auto a = v.array();
        switch (a->recordKind) {
        case Array::RecordKind::SinglePrimitive: return TypeInfo::primitiveArray(a->elementType.primitive);
        case Array::RecordKind::SingleString: return TypeInfo::stringArray();
        case Array::RecordKind::SingleObject: return TypeInfo::objectArray();
        case Array::RecordKind::BinaryArray:
            if (a->rank() == 1 && a->arrayType == BinaryArrayType::Single) {
                const TypeInfo& e = a->elementType;
                if (e.binaryType == BinaryType::Class || e.binaryType == BinaryType::SystemClass)
                    return TypeInfo::classType(e.className + QStringLiteral("[]"), e.libraryName);
                if (e.binaryType == BinaryType::Primitive) return TypeInfo::primitiveArray(e.primitive);
                if (e.binaryType == BinaryType::String) return TypeInfo::stringArray();
                if (e.binaryType == BinaryType::Object) return TypeInfo::objectArray();
            }
            return TypeInfo::object();
        }
        return TypeInfo::object();
    }
    case Value::Kind::Object: {
        auto o = v.object();
        return TypeInfo::classType(o->className, o->libraryName);
    }
    }
    return TypeInfo::object();
}

namespace {

class Writer {
public:
    QByteArray run(const Value& root) {
        if (!root.isObject() && !root.isArray()) throw fr::Exception(QStringLiteral("NRBF root must be an object or array"));
        out_.reserve(1 << 20);
        u8(0);  // SerializedStreamHeader
        i32(1);
        i32(-1);
        i32(1);
        i32(0);
        idFor(root);  // root gets id 1 and is queued first
        while (!queue_.empty()) {
            const Value v = queue_.front();
            queue_.pop_front();
            writeTopLevel(v);
        }
        u8(11);  // MessageEnd
        return out_;
    }

private:
    // ---- primitive output ---------------------------------------------------
    template <typename T>
    void raw(T v) {
        char buf[sizeof(T)];
        std::memcpy(buf, &v, sizeof(T));
        out_.append(buf, sizeof(T));
    }
    void u8(uint8_t v) { out_.append(static_cast<char>(v)); }
    void i32(int32_t v) { raw(v); }
    void lps(const QString& s) {
        const QByteArray utf8 = s.toUtf8();
        uint32_t len = static_cast<uint32_t>(utf8.size());
        do {
            uint8_t b = len & 0x7F;
            len >>= 7;
            if (len) b |= 0x80;
            u8(b);
        } while (len);
        out_.append(utf8);
    }

    void primitive(PrimitiveType t, const Value& v) {
        switch (t) {
        case PrimitiveType::Boolean: u8(v.toBool() ? 1 : 0); break;
        case PrimitiveType::Byte: u8(static_cast<uint8_t>(v.toUInt64())); break;
        case PrimitiveType::SByte: raw(static_cast<int8_t>(v.toInt64())); break;
        case PrimitiveType::Char: {
            const QString s = v.toString();
            const QByteArray b = (s.isEmpty() ? QString(QChar(0)) : s.left(1)).toUtf8();
            out_.append(b);
            break;
        }
        case PrimitiveType::Decimal: {
            QString s = v.kind() == Value::Kind::Decimal ? v.toString() : QString::number(v.toDouble(), 'g', 17);
            lps(s);
            break;
        }
        case PrimitiveType::Double: raw(v.toDouble()); break;
        case PrimitiveType::Single: raw(static_cast<float>(v.toDouble())); break;
        case PrimitiveType::Int16: raw(static_cast<int16_t>(v.toInt64())); break;
        case PrimitiveType::Int32: raw(static_cast<int32_t>(v.toInt64())); break;
        case PrimitiveType::Int64: raw(static_cast<int64_t>(v.toInt64())); break;
        case PrimitiveType::UInt16: raw(static_cast<uint16_t>(v.toUInt64())); break;
        case PrimitiveType::UInt32: raw(static_cast<uint32_t>(v.toUInt64())); break;
        case PrimitiveType::UInt64: raw(static_cast<uint64_t>(v.toUInt64())); break;
        case PrimitiveType::TimeSpan: raw(static_cast<int64_t>(v.toTimeSpan().ticks())); break;
        case PrimitiveType::DateTime: raw(static_cast<uint64_t>(v.dateTimeRaw())); break;
        case PrimitiveType::String: lps(v.toString()); break;
        case PrimitiveType::Null: break;
        default: throw fr::Exception(QStringLiteral("NRBF writer: invalid primitive type %1").arg(static_cast<int>(t)));
        }
    }

    // ---- ids ----------------------------------------------------------------
    static const void* nodeKey(const Value& v) {
        if (auto o = v.object()) return o.get();
        if (auto a = v.array()) return a.get();
        return nullptr;
    }

    // Id of a reference-type node; assigns one and queues the node if new.
    int32_t idFor(const Value& v) {
        if (const void* key = nodeKey(v)) {
            auto it = ids_.find(key);
            if (it != ids_.end()) return it->second;
            const int32_t id = nextId_++;
            ids_.emplace(key, id);
            queue_.push_back(v);
            return id;
        }
        // byte[] values have no identity: each occurrence becomes its own array object.
        const int32_t id = nextId_++;
        pendingBytesIds_.push_back(id);
        queue_.push_back(v);
        return id;
    }

    int32_t libraryId(const QString& name) {
        auto it = libraries_.find(name);
        if (it != libraries_.end()) return it.value();
        const int32_t id = nextId_++;
        libraries_.insert(name, id);
        u8(12);  // BinaryLibrary
        i32(id);
        lps(name);
        return id;
    }

    void ensureLibrary(const TypeInfo& t) {
        if (t.binaryType == BinaryType::Class) libraryId(t.libraryName);
    }

    void additionalInfo(const TypeInfo& t) {
        switch (t.binaryType) {
        case BinaryType::Primitive:
        case BinaryType::PrimitiveArray: u8(static_cast<uint8_t>(t.primitive)); break;
        case BinaryType::SystemClass: lps(t.className); break;
        case BinaryType::Class:
            lps(t.className);
            i32(libraryId(t.libraryName));
            break;
        default: break;
        }
    }

    // ---- records ------------------------------------------------------------
    void writeTopLevel(const Value& v) {
        if (auto o = v.object()) {
            writeObjectRecord(*o, ids_.at(o.get()));
        } else if (auto a = v.array()) {
            writeArrayRecord(*a, ids_.at(a.get()));
        } else if (v.isBytes()) {
            const int32_t id = pendingBytesIds_.front();
            pendingBytesIds_.pop_front();
            const QByteArray b = v.toBytes();
            u8(15);  // ArraySinglePrimitive
            i32(id);
            i32(static_cast<int32_t>(b.size()));
            u8(static_cast<uint8_t>(PrimitiveType::Byte));
            out_.append(b);
        }
    }

    void writeObjectRecord(const Object& o, int32_t id) {
        const size_t n = o.members.size();
        std::vector<TypeInfo> types;
        types.reserve(n);
        for (const auto& m : o.members) types.push_back(m.type ? *m.type : inferType(m.value));

        // Libraries must be defined before the record that references them.
        if (!o.libraryName.isEmpty()) libraryId(o.libraryName);
        for (const auto& t : types) ensureLibrary(t);

        QString sig = o.className + QChar(1) + o.libraryName;
        for (size_t i = 0; i < n; ++i)
            sig += QChar(2) + o.members[i].name + QChar(3) + QString::number(static_cast<int>(types[i].binaryType)) +
                   QChar(4) + QString::number(static_cast<int>(types[i].primitive)) + QChar(5) + types[i].className +
                   QChar(6) + types[i].libraryName;
        auto mit = metadata_.find(sig);
        if (mit != metadata_.end()) {
            u8(1);  // ClassWithId
            i32(id);
            i32(mit.value());
        } else {
            metadata_.insert(sig, id);
            u8(o.libraryName.isEmpty() ? 4 : 5);  // SystemClassWithMembersAndTypes / ClassWithMembersAndTypes
            i32(id);
            lps(o.className);
            i32(static_cast<int32_t>(n));
            for (const auto& m : o.members) lps(m.name);
            for (const auto& t : types) u8(static_cast<uint8_t>(t.binaryType));
            for (const auto& t : types) additionalInfo(t);
            if (!o.libraryName.isEmpty()) i32(libraryId(o.libraryName));
        }
        for (size_t i = 0; i < n; ++i) writeValue(o.members[i].value, types[i]);
    }

    void writeElements(const Array& a) {
        const bool primitiveElements = a.elementType.binaryType == BinaryType::Primitive;
        if (primitiveElements) {
            for (const auto& v : a.items) primitive(a.elementType.primitive, v);
            return;
        }
        size_t i = 0;
        while (i < a.items.size()) {
            if (a.items[i].isNull()) {
                size_t j = i;
                while (j < a.items.size() && a.items[j].isNull()) ++j;
                const size_t run = j - i;
                if (run == 1) {
                    u8(10);  // ObjectNull
                } else if (run < 256) {
                    u8(13);  // ObjectNullMultiple256
                    u8(static_cast<uint8_t>(run));
                } else {
                    u8(14);  // ObjectNullMultiple
                    i32(static_cast<int32_t>(run));
                }
                i = j;
                continue;
            }
            writeValue(a.items[i], a.elementType);
            ++i;
        }
    }

    void writeArrayRecord(const Array& a, int32_t id) {
        const bool single = a.rank() == 1 && a.lowerBounds.empty() &&
                            (a.recordKind != Array::RecordKind::BinaryArray || a.arrayType == BinaryArrayType::Single);
        const int32_t len = static_cast<int32_t>(a.items.size());
        if (single && a.recordKind == Array::RecordKind::SinglePrimitive) {
            u8(15);
            i32(id);
            i32(len);
            u8(static_cast<uint8_t>(a.elementType.primitive));
            writeElements(a);
            return;
        }
        if (single && (a.recordKind == Array::RecordKind::SingleObject || a.recordKind == Array::RecordKind::SingleString)) {
            u8(a.recordKind == Array::RecordKind::SingleObject ? 16 : 17);
            i32(id);
            i32(len);
            writeElements(a);
            return;
        }
        // BinaryArray
        ensureLibrary(a.elementType);
        std::vector<int32_t> lengths = a.lengths;
        if (lengths.empty()) lengths = {len};
        size_t total = 1;
        for (int32_t l : lengths) total *= static_cast<size_t>(l);
        if (total != a.items.size()) throw fr::Exception(QStringLiteral("NRBF writer: array lengths do not match item count"));
        BinaryArrayType at = a.recordKind == Array::RecordKind::BinaryArray ? a.arrayType : BinaryArrayType::Single;
        u8(7);
        i32(id);
        u8(static_cast<uint8_t>(at));
        i32(static_cast<int32_t>(lengths.size()));
        for (int32_t l : lengths) i32(l);
        if (at == BinaryArrayType::SingleOffset || at == BinaryArrayType::JaggedOffset || at == BinaryArrayType::RectangularOffset) {
            for (size_t r = 0; r < lengths.size(); ++r) i32(r < a.lowerBounds.size() ? a.lowerBounds[r] : 0);
        }
        u8(static_cast<uint8_t>(a.elementType.binaryType));
        additionalInfo(a.elementType);
        writeElements(a);
    }

    // Writes a member / element value whose declared type is `declared`.
    void writeValue(const Value& v, const TypeInfo& declared) {
        if (declared.binaryType == BinaryType::Primitive) {
            primitive(declared.primitive, v);
            return;
        }
        switch (v.kind()) {
        case Value::Kind::Null: u8(10); return;
        case Value::Kind::String: {
            const QString s = v.toString();
            auto it = strings_.find(s);
            if (it != strings_.end()) {
                u8(9);  // MemberReference
                i32(it.value());
                return;
            }
            const int32_t id = nextId_++;
            strings_.insert(s, id);
            u8(6);  // BinaryObjectString
            i32(id);
            lps(s);
            return;
        }
        case Value::Kind::Bytes:
        case Value::Kind::Array:
            u8(9);
            i32(idFor(v));
            return;
        case Value::Kind::Object: {
            auto o = v.object();
            if (o->isValueType) {
                writeObjectRecord(*o, -(nextId_++));
                return;
            }
            u8(9);
            i32(idFor(v));
            return;
        }
        default:
            // Boxed primitive.
            u8(8);  // MemberPrimitiveTyped
            u8(static_cast<uint8_t>(v.primitiveType()));
            primitive(v.primitiveType(), v);
            return;
        }
    }

    QByteArray out_;
    int32_t nextId_ = 1;
    std::unordered_map<const void*, int32_t> ids_;
    std::deque<Value> queue_;
    std::deque<int32_t> pendingBytesIds_;
    QHash<QString, int32_t> libraries_;
    QHash<QString, int32_t> strings_;
    QHash<QString, int32_t> metadata_;
};

}  // namespace

QByteArray writeBytes(const Value& root) {
    Writer w;
    return w.run(root);
}

void writeStream(QIODevice& device, const Value& root) {
    const QByteArray b = writeBytes(root);
    if (device.write(b) != b.size()) throw fr::Exception(QStringLiteral("Write error: %1").arg(device.errorString()));
}

}  // namespace fr::io::nrbf
