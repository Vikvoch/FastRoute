// Port of QuickRoute.BusinessEntities.Importers.WorkProgressEventArgs.
#pragma once

namespace fr::importers {

class WorkProgressEventArgs {
public:
    explicit WorkProgressEventArgs(double percentCompleted) : percentCompleted_(percentCompleted) {}
    double percentCompleted() const { return percentCompleted_; }
    void setPercentCompleted(double v) { percentCompleted_ = v; }

private:
    double percentCompleted_ = 0.0;
};

}  // namespace fr::importers
