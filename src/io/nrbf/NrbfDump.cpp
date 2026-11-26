#include "io/nrbf/NrbfDump.h"

#include <QMap>
#include <QSet>
#include <QStringList>

#include <cmath>
#include <cstring>
#include <map>
#include <unordered_map>
#include <unordered_set>

namespace fr::io::nrbf {

namespace {

const void* nodeKey(const Value& v) {
    if (auto o = v.object()) return o.get();
    if (auto a = v.array()) return a.get();
    return nullptr;
}

class TreeDumper {
public:
    explicit TreeDumper(const DumpOptions& o) : opts_(o) {}

    QString run(const Value& root) {
        value(root, 0);
        return out_;
    }

private:
    void line(int depth, const QString& s) {
        out_ += QString(depth * 2, QLatin1Char(' '));
        out_ += s;
        out_ += QLatin1Char('\n');
    }

    // Writes the remainder of a line that started with "name: " and children below.
    void value(const Value& v, int depth, const QString& prefix = {}) {
        const void* key = nodeKey(v);
        if (key) {
            auto it = seen_.find(key);
            if (it != seen_.end()) {
                line(depth, prefix + QStringLiteral("@%1 (shared) %2").arg(it->second).arg(v.debugString()));
                return;
            }
            seen_.emplace(key, ++counter_);
        }
        if (depth > opts_.maxDepth) {
            line(depth, prefix + QStringLiteral("..."));
            return;
        }
        if (auto o = v.object()) {
            line(depth, prefix + QStringLiteral("#%1 %2%3%4")
                                     .arg(counter_)
                                     .arg(o->className)
                                     .arg(o->libraryName.isEmpty() ? QString() : QStringLiteral(" [%1]").arg(o->libraryName.section(QLatin1Char(','), 0, 0)))
                                     .arg(o->isValueType ? QStringLiteral(" (inline)") : QString()));
            for (const auto& m : o->members) {
                QString p = m.name;
                if (opts_.showTypes && m.type) p += QStringLiteral(" <%1>").arg(m.type->toString());
                p += QStringLiteral(": ");
                if (m.value.isObject() || m.value.isArray()) value(m.value, depth + 1, p);
                else line(depth + 1, p + m.value.debugString());
            }
            return;
        }
        if (auto a = v.array()) {
            QStringList dims;
            for (int32_t l : a->lengths) dims << QString::number(l);
            line(depth, prefix + QStringLiteral("#%1 %2[%3]%4").arg(counter_).arg(a->elementType.toString(), dims.join(QLatin1Char(',')),
                                                                                   a->lowerBounds.empty() ? QString() : QStringLiteral(" (offset)")));
            const int n = static_cast<int>(a->items.size());
            const int shown = std::min(n, opts_.maxArrayItems);
            for (int i = 0; i < shown; ++i) {
                const QString p = QStringLiteral("[%1]: ").arg(i);
                const Value& item = a->items[static_cast<size_t>(i)];
                if (item.isObject() || item.isArray()) value(item, depth + 1, p);
                else line(depth + 1, p + item.debugString());
            }
            if (shown < n) line(depth + 1, QStringLiteral("... %1 more").arg(n - shown));
            return;
        }
        line(depth, prefix + v.debugString());
    }

    const DumpOptions& opts_;
    QString out_;
    std::unordered_map<const void*, int> seen_;
    int counter_ = 0;
};

QString kindName(const Value& v) {
    switch (v.kind()) {
    case Value::Kind::Null: return QStringLiteral("null");
    case Value::Kind::Bool:
    case Value::Kind::Int:
    case Value::Kind::UInt:
    case Value::Kind::Double:
    case Value::Kind::Char:
    case Value::Kind::Decimal:
    case Value::Kind::DateTime:
    case Value::Kind::TimeSpan: return toString(v.primitiveType());
    case Value::Kind::String: return QStringLiteral("string");
    case Value::Kind::Bytes: return QStringLiteral("byte[]");
    case Value::Kind::Object: return QStringLiteral("obj:") + v.object()->className;
    case Value::Kind::Array: {
        auto a = v.array();
        QString k;
        switch (a->recordKind) {
        case Array::RecordKind::SinglePrimitive: k = QStringLiteral("ArraySinglePrimitive"); break;
        case Array::RecordKind::SingleObject: k = QStringLiteral("ArraySingleObject"); break;
        case Array::RecordKind::SingleString: k = QStringLiteral("ArraySingleString"); break;
        case Array::RecordKind::BinaryArray: k = QStringLiteral("BinaryArray"); break;
        }
        return QStringLiteral("%1<%2>").arg(k, a->elementType.toString());
    }
    }
    return {};
}

struct MemberStats {
    QSet<QString> declared;
    QSet<QString> observed;
};

struct ClassStats {
    int instances = 0;
    int inlineInstances = 0;
    QStringList memberOrder;
    QMap<QString, MemberStats> members;
    QSet<QString> arrayElementKinds;  // for arrays held by this class's members
};

class SchemaCollector {
public:
    void visit(const Value& v) {
        const void* key = nodeKey(v);
        if (!key) return;
        if (!seen_.insert(key).second) return;
        if (auto o = v.object()) {
            const QString cls = o->className + QStringLiteral("  |  ") +
                                (o->libraryName.isEmpty() ? QStringLiteral("(system)") : o->libraryName);
            ClassStats& cs = classes_[cls];
            cs.instances++;
            if (o->isValueType) cs.inlineInstances++;
            for (const auto& m : o->members) {
                if (!cs.memberOrder.contains(m.name)) cs.memberOrder << m.name;
                MemberStats& ms = cs.members[m.name];
                ms.declared.insert(m.type ? m.type->toString() + QStringLiteral(" (") + toString(m.type->binaryType) + QLatin1Char(')')
                                          : QStringLiteral("(untyped)"));
                ms.observed.insert(kindName(m.value));
                if (auto a = m.value.array()) {
                    for (const auto& item : a->items) ms.observed.insert(QStringLiteral("  item ") + kindName(item));
                }
                visit(m.value);
            }
        } else if (auto a = v.array()) {
            for (const auto& item : a->items) visit(item);
        }
    }

    QString text() const {
        QString out;
        for (auto it = classes_.begin(); it != classes_.end(); ++it) {
            const ClassStats& cs = it.value();
            out += QStringLiteral("CLASS %1\n  instances: %2%3\n").arg(it.key()).arg(cs.instances)
                       .arg(cs.inlineInstances ? QStringLiteral(" (inline: %1)").arg(cs.inlineInstances) : QString());
            for (const QString& name : cs.memberOrder) {
                const MemberStats& ms = cs.members[name];
                QStringList d(ms.declared.begin(), ms.declared.end());
                QStringList o(ms.observed.begin(), ms.observed.end());
                d.sort();
                o.sort();
                // Limit noisy item kind lists.
                if (o.size() > 12) o = o.mid(0, 12) << QStringLiteral("...");
                out += QStringLiteral("  - %1 : %2\n      values: %3\n").arg(name, d.join(QStringLiteral(" / ")), o.join(QStringLiteral(", ")));
            }
        }
        return out;
    }

private:
    std::unordered_set<const void*> seen_;
    QMap<QString, ClassStats> classes_;
};

class Comparer {
public:
    bool equal(const Value& a, const Value& b, const QString& path) {
        if (a.kind() != b.kind()) return fail(path, QStringLiteral("kind %1 vs %2").arg(a.debugString(), b.debugString()));
        switch (a.kind()) {
        case Value::Kind::Null: return true;
        case Value::Kind::Object: return objects(*a.object(), *b.object(), a, b, path);
        case Value::Kind::Array: return arrays(*a.array(), *b.array(), a, b, path);
        case Value::Kind::Bytes:
            if (a.toBytes() != b.toBytes()) return fail(path, QStringLiteral("byte[] contents differ"));
            return true;
        case Value::Kind::Double: {
            const double x = a.toDouble(), y = b.toDouble();
            if (a.primitiveType() != b.primitiveType()) return fail(path, QStringLiteral("primitive type differs"));
            if (std::memcmp(&x, &y, sizeof(double)) != 0 && !(std::isnan(x) && std::isnan(y)))
                return fail(path, QStringLiteral("%1 vs %2").arg(a.debugString(), b.debugString()));
            return true;
        }
        case Value::Kind::String:
        case Value::Kind::Char:
        case Value::Kind::Decimal:
            if (a.toString() != b.toString()) return fail(path, QStringLiteral("%1 vs %2").arg(a.debugString(), b.debugString()));
            return true;
        default:
            if (a.primitiveType() != b.primitiveType() || a.toUInt64() != b.toUInt64())
                return fail(path, QStringLiteral("%1 vs %2").arg(a.debugString(), b.debugString()));
            return true;
        }
    }

    QString difference;

private:
    bool fail(const QString& path, const QString& msg) {
        if (difference.isEmpty()) difference = path + QStringLiteral(": ") + msg;
        return false;
    }

    bool visited(const Value& a, const Value& b, const QString& path, bool& ok) {
        const void* ka = nodeKey(a);
        const void* kb = nodeKey(b);
        auto it = pairs_.find(ka);
        if (it != pairs_.end()) {
            ok = it->second == kb || fail(path, QStringLiteral("sharing differs"));
            return true;
        }
        pairs_.emplace(ka, kb);
        return false;
    }

    bool objects(const Object& x, const Object& y, const Value& a, const Value& b, const QString& path) {
        bool ok = true;
        if (visited(a, b, path, ok)) return ok;
        if (x.className != y.className) return fail(path, QStringLiteral("class %1 vs %2").arg(x.className, y.className));
        if (x.libraryName != y.libraryName) return fail(path, QStringLiteral("library %1 vs %2").arg(x.libraryName, y.libraryName));
        if (x.members.size() != y.members.size()) return fail(path, QStringLiteral("member count differs"));
        for (size_t i = 0; i < x.members.size(); ++i) {
            const Member& mx = x.members[i];
            const Member& my = y.members[i];
            const QString p = path + QLatin1Char('.') + mx.name;
            if (mx.name != my.name) return fail(p, QStringLiteral("member name %1 vs %2").arg(mx.name, my.name));
            if (mx.type && my.type && !(*mx.type == *my.type))
                return fail(p, QStringLiteral("declared type %1 vs %2").arg(mx.type->toString(), my.type->toString()));
            if (!equal(mx.value, my.value, p)) return false;
        }
        return true;
    }

    bool arrays(const Array& x, const Array& y, const Value& a, const Value& b, const QString& path) {
        bool ok = true;
        if (visited(a, b, path, ok)) return ok;
        if (!(x.elementType == y.elementType)) return fail(path, QStringLiteral("element type differs"));
        if (x.lengths != y.lengths || x.lowerBounds != y.lowerBounds) return fail(path, QStringLiteral("array shape differs"));
        if (x.items.size() != y.items.size()) return fail(path, QStringLiteral("item count differs"));
        for (size_t i = 0; i < x.items.size(); ++i)
            if (!equal(x.items[i], y.items[i], path + QStringLiteral("[%1]").arg(i))) return false;
        return true;
    }

    std::unordered_map<const void*, const void*> pairs_;
};

}  // namespace

QString dumpTree(const Value& root, const DumpOptions& opts) {
    TreeDumper d(opts);
    return d.run(root);
}

QString dumpSchema(const std::vector<Value>& roots) {
    SchemaCollector c;
    for (const auto& r : roots) c.visit(r);
    return c.text();
}

bool structurallyEqual(const Value& a, const Value& b, QString* difference) {
    Comparer c;
    const bool eq = c.equal(a, b, QStringLiteral("root"));
    if (!eq && difference) *difference = c.difference;
    return eq;
}

}  // namespace fr::io::nrbf
