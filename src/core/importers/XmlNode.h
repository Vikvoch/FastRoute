// FastRoute: minimal read-only-ish XML element tree built with QXmlStreamReader. Replaces the
// XPathDocument / XmlDocument / XmlSerializer usage of the original importers (QDomDocument is not used).
#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QXmlStreamAttributes>
#include <QXmlStreamNamespaceDeclarations>

#include <memory>
#include <vector>

class QXmlStreamWriter;

namespace fr::importers {

class XmlNode;
using XmlNodePtr = std::shared_ptr<XmlNode>;

class XmlNode {
public:
    QString namespaceUri;
    QString localName;
    QString qualifiedName;  // prefix:localName as written in the file
    QXmlStreamAttributes attributes;
    QXmlStreamNamespaceDeclarations namespaceDeclarations;
    QString text;  // concatenated character data directly inside this element
    std::vector<XmlNodePtr> children;
    XmlNode* parent = nullptr;

    // First child element with the given namespace and local name (nullptr if none).
    XmlNode* child(const QString& ns, const QString& local) const;
    // Follows a chain of child names in one namespace ("ns:a/ns:b").
    XmlNode* path(const QString& ns, const QStringList& locals) const;
    std::vector<XmlNode*> childElements(const QString& ns, const QString& local) const;
    // All descendants (document order, not including this) with the given name ("//ns:local").
    std::vector<XmlNode*> descendants(const QString& ns, const QString& local) const;

    bool hasAttribute(const QString& local) const { return attributes.hasAttribute(local); }
    QString attribute(const QString& local) const { return attributes.value(local).toString(); }

    // XPath string value: concatenation of all descendant text.
    QString innerText() const;
    void setInnerText(const QString& v) { children.clear(); text = v; }

    // Parses an XML document and returns the root element. Throws fr::Exception on malformed XML.
    static XmlNodePtr parse(const QByteArray& data);
    // Reads and parses a file. Throws fr::Exception if the file can't be read or parsed.
    static XmlNodePtr parseFile(const QString& fileName);

    // Writes the element tree (namespace declarations and qualified names preserved).
    void write(QXmlStreamWriter& writer) const;
    static void save(const XmlNode& root, const QString& fileName);

private:
    void collectDescendants(const QString& ns, const QString& local, std::vector<XmlNode*>& out) const;
};

}  // namespace fr::importers
