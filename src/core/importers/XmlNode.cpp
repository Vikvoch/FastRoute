#include "core/importers/XmlNode.h"

#include "core/Foundation.h"

#include <QFile>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

namespace fr::importers {

XmlNode* XmlNode::child(const QString& ns, const QString& local) const {
    for (const auto& c : children)
        if (c->localName == local && c->namespaceUri == ns) return c.get();
    return nullptr;
}

XmlNode* XmlNode::path(const QString& ns, const QStringList& locals) const {
    const XmlNode* node = this;
    for (const QString& local : locals) {
        node = node->child(ns, local);
        if (!node) return nullptr;
    }
    return const_cast<XmlNode*>(node);
}

std::vector<XmlNode*> XmlNode::childElements(const QString& ns, const QString& local) const {
    std::vector<XmlNode*> result;
    for (const auto& c : children)
        if (c->localName == local && c->namespaceUri == ns) result.push_back(c.get());
    return result;
}

std::vector<XmlNode*> XmlNode::descendants(const QString& ns, const QString& local) const {
    std::vector<XmlNode*> result;
    collectDescendants(ns, local, result);
    return result;
}

void XmlNode::collectDescendants(const QString& ns, const QString& local, std::vector<XmlNode*>& out) const {
    for (const auto& c : children) {
        if (c->localName == local && c->namespaceUri == ns) out.push_back(c.get());
        c->collectDescendants(ns, local, out);
    }
}

QString XmlNode::innerText() const {
    if (children.empty()) return text;
    QString s = text;
    for (const auto& c : children) s += c->innerText();
    return s;
}

XmlNodePtr XmlNode::parse(const QByteArray& data) {
    QXmlStreamReader reader(data);
    XmlNodePtr root;
    std::vector<XmlNode*> stack;
    while (!reader.atEnd()) {
        const auto token = reader.readNext();
        switch (token) {
            case QXmlStreamReader::StartElement: {
                auto node = std::make_shared<XmlNode>();
                node->namespaceUri = reader.namespaceUri().toString();
                node->localName = reader.name().toString();
                node->qualifiedName = reader.qualifiedName().toString();
                node->attributes = reader.attributes();
                node->namespaceDeclarations = reader.namespaceDeclarations();
                if (stack.empty()) {
                    root = node;
                } else {
                    node->parent = stack.back();
                    stack.back()->children.push_back(node);
                }
                stack.push_back(node.get());
                break;
            }
            case QXmlStreamReader::EndElement:
                if (!stack.empty()) stack.pop_back();
                break;
            case QXmlStreamReader::Characters:
                if (!stack.empty()) stack.back()->text += reader.text();
                break;
            default:
                break;
        }
    }
    if (reader.hasError()) throw Exception(QStringLiteral("XML error at line %1: %2").arg(reader.lineNumber()).arg(reader.errorString()));
    if (!root) throw Exception(QStringLiteral("The XML document has no root element."));
    return root;
}

XmlNodePtr XmlNode::parseFile(const QString& fileName) {
    QFile file(fileName);
    if (!file.open(QIODevice::ReadOnly)) throw Exception(QStringLiteral("Could not open file %1: %2").arg(fileName, file.errorString()));
    return parse(file.readAll());
}

void XmlNode::write(QXmlStreamWriter& writer) const {
    writer.writeStartElement(qualifiedName);
    for (const auto& d : namespaceDeclarations) {
        if (d.prefix().isEmpty())
            writer.writeAttribute(QStringLiteral("xmlns"), d.namespaceUri().toString());
        else
            writer.writeAttribute(QStringLiteral("xmlns:") + d.prefix().toString(), d.namespaceUri().toString());
    }
    for (const auto& a : attributes) writer.writeAttribute(a.qualifiedName().toString(), a.value().toString());
    if (!text.isEmpty()) writer.writeCharacters(text);
    for (const auto& c : children) c->write(writer);
    writer.writeEndElement();
}

void XmlNode::save(const XmlNode& root, const QString& fileName) {
    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        throw Exception(QStringLiteral("Could not write file %1: %2").arg(fileName, file.errorString()));
    QXmlStreamWriter writer(&file);
    writer.writeStartDocument();
    root.write(writer);
    writer.writeEndDocument();
}

}  // namespace fr::importers
