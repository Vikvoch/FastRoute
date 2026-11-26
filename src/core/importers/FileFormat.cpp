#include "core/importers/FileFormat.h"

namespace fr::importers {

QStringList FileFormat::extensions() const {
    const int index = fileFilter_.lastIndexOf('|');
    const QStringList parts = fileFilter_.mid(index + 1).split(';');
    QStringList list;
    for (const QString& text : parts) {
        QString s = text;
        while (s.startsWith('*')) s.remove(0, 1);
        list.append(s);
    }
    return list;
}

QString FileFormat::toString() const {
    const int length = fileFilter_.lastIndexOf('|');
    return fileFilter_.left(length);
}

QString FileFormat::toQtFilter() const {
    const int index = fileFilter_.lastIndexOf('|');
    if (index < 0) return fileFilter_;
    QString description = fileFilter_.left(index);
    // Strip the "(*.a; *.b)" part from the description and rebuild it from the patterns.
    const int paren = description.lastIndexOf('(');
    if (paren > 0 && description.endsWith(')')) description = description.left(paren).trimmed();
    QStringList patterns = fileFilter_.mid(index + 1).split(';', Qt::SkipEmptyParts);
    for (QString& p : patterns) p = p.trimmed();
    return description + QStringLiteral(" (") + patterns.join(' ') + ')';
}

bool FileFormat::matches(const QString& fileName) const {
    for (const QString& ext : extensions()) {
        if (ext == QStringLiteral(".*")) return true;
        if (!ext.isEmpty() && fileName.endsWith(ext, Qt::CaseInsensitive)) return true;
    }
    return false;
}

}  // namespace fr::importers
