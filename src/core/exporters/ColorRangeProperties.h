// Port of QuickRoute.BusinessEntities.Exporters.ColorRangeProperties.
#pragma once

#include "core/Fwd.h"

#include <QString>

#include <memory>

namespace fr::exporters {

class ColorRangeProperties {
public:
    const numeric::ScaleCreatorBasePtr& scaleCreator() const { return scaleCreator_; }
    void setScaleCreator(const numeric::ScaleCreatorBasePtr& v) { scaleCreator_ = v; }
    const numeric::NumericConverterPtr& numericConverter() const { return numericConverter_; }
    void setNumericConverter(const numeric::NumericConverterPtr& v) { numericConverter_ = v; }
    const QString& scaleCaption() const { return scaleCaption_; }
    void setScaleCaption(const QString& v) { scaleCaption_ = v; }
    const QString& scaleUnit() const { return scaleUnit_; }
    void setScaleUnit(const QString& v) { scaleUnit_ = v; }

private:
    numeric::ScaleCreatorBasePtr scaleCreator_;
    numeric::NumericConverterPtr numericConverter_;
    QString scaleCaption_;
    QString scaleUnit_;
};
using ColorRangePropertiesPtr = std::shared_ptr<ColorRangeProperties>;

}  // namespace fr::exporters
