// Port of QuickRoute.BusinessEntities.ExternalRoutePropertyRetriever.
#pragma once

#include "core/Fwd.h"
#include "core/SessionSettings.h"

#include <QString>

#include <functional>

namespace fr {

class ExternalRoutePropertyRetriever {
public:
    explicit ExternalRoutePropertyRetriever(const SessionSettingsPtr& sessionSettings) : sessionSettings_(sessionSettings) {}
    const SessionSettingsPtr& sessionSettings() const { return sessionSettings_; }

    double retrieveExternalProperty(const QString& name) const {
        if (name.toLower() == QLatin1String("circletimeradius")) return sessionSettings_->circleTimeRadius();
        return 0.0;
    }

    // The C# method group used as RetrieveExternalPropertyDelegate.
    std::function<double(const QString&)> delegate() const {
        auto s = sessionSettings_;
        return [s](const QString& name) { return ExternalRoutePropertyRetriever(s).retrieveExternalProperty(name); };
    }

private:
    SessionSettingsPtr sessionSettings_;
};

}  // namespace fr
