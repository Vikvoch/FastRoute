// Port of QuickRoute.BusinessEntities.DocumentProperties.
#pragma once

#include <QString>

namespace fr {

class DocumentProperties {
public:
    const QString& name() const { return name_; }
    void setName(const QString& v) { name_ = v; }

private:
    QString name_;  // may be a null QString (C# null)
};

}  // namespace fr
