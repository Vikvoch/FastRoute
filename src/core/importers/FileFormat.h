// Port of QuickRoute.BusinessEntities.Importers.FileFormat.
// fileFilter is a WinForms filter string "Description (*.a; *.b)|*.a;*.b".
#pragma once

#include <QString>
#include <QStringList>

namespace fr::importers {

class FileFormat {
public:
    explicit FileFormat(const QString& fileFilter) : fileFilter_(fileFilter) {}
    virtual ~FileFormat() = default;

    const QString& fileFilter() const { return fileFilter_; }
    void setFileFilter(const QString& v) { fileFilter_ = v; }

    // Extensions after the last '|', with leading '*' trimmed, e.g. {".gpx", ".gpx.gz"}.
    QStringList extensions() const;

    // Description part (before the last '|').
    QString toString() const;

    // FastRoute: the filter converted to Qt QFileDialog syntax "Description (*.a *.b)".
    QString toQtFilter() const;
    // FastRoute: true if fileName ends with one of the extensions (case-insensitive, unlike the
    // case-sensitive EndsWith in the original UI code).
    bool matches(const QString& fileName) const;

private:
    QString fileFilter_;
};

}  // namespace fr::importers
