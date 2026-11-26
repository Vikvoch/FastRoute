// Port of QuickRoute.BusinessEntities.LongLatFormatter.
#pragma once

#include <QString>

namespace fr {

class LongLatFormatter {
public:
    LongLatFormatter(const QString& n, const QString& s, const QString& e, const QString& w, bool secondsVisible,
                     int secondDecimalPlaces)
        : n_(n), s_(s), e_(e), w_(w), secondsVisible_(secondsVisible), secondDecimalPlaces_(secondDecimalPlaces) {}

    const QString& n() const { return n_; }
    void setN(const QString& v) { n_ = v; }
    const QString& s() const { return s_; }
    void setS(const QString& v) { s_ = v; }
    const QString& e() const { return e_; }
    void setE(const QString& v) { e_ = v; }
    const QString& w() const { return w_; }
    void setW(const QString& v) { w_ = v; }
    bool secondsVisible() const { return secondsVisible_; }
    void setSecondsVisible(bool v) { secondsVisible_ = v; }
    int secondDecimalPlaces() const { return secondDecimalPlaces_; }
    void setSecondDecimalPlaces(int v) { secondDecimalPlaces_ = v; }

private:
    QString n_, s_, e_, w_;
    bool secondsVisible_ = false;
    int secondDecimalPlaces_ = 0;
};

}  // namespace fr
