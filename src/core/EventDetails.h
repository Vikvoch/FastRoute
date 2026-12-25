// FastRoute: the course and the result of an event (event.json and ORIS).
#pragma once

#include <QJsonValue>
#include <QString>

#include <optional>

namespace fr::database {

// The course as set, not as run. Missing values are unknown.
struct Course {
    std::optional<double> lengthKm;
    std::optional<double> climbM;
    std::optional<int> controls;

    bool operator==(const Course&) const = default;
    bool isEmpty() const { return *this == Course(); }
    QJsonValue toJson() const;  // null if empty
    static Course fromJson(const QJsonValue& v);
};

struct Result {
    std::optional<int> place;
    std::optional<int> starters;
    std::optional<int> timeS;
    std::optional<int> lossS;  // behind the winner
    QString status;            // empty if classified, otherwise as in ORIS, e.g. "DISK", "MS"

    bool operator==(const Result&) const = default;
    bool isEmpty() const { return *this == Result(); }
    QJsonValue toJson() const;  // null if empty
    static Result fromJson(const QJsonValue& v);
};

// "51:07" or "1:02:03" (ORIS also writes "102:03"); nullopt if it is not a time.
std::optional<int> parseDuration(const QString& text);
QString durationText(int seconds);

}  // namespace fr::database
