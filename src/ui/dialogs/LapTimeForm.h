// Port of QuickRoute.Controls.Forms.LapTimeForm ("Add split time").
#pragma once

#include "core/Foundation.h"
#include "core/Fwd.h"

#include <QDialog>

#include <optional>

class QLabel;
class QLineEdit;
class QPushButton;

namespace fr::ui {

class LapTimeForm : public QDialog {
    Q_OBJECT
public:
    explicit LapTimeForm(QWidget* parent = nullptr);

    const DateTime& initialTime() const { return initialTime_; }
    void setInitialTime(const DateTime& v);

    const SessionPtr& session() const { return session_; }
    void setSession(const SessionPtr& v) { session_ = v; }

    // The entered time (UTC). Falls back to the initial time when the text can't be parsed.
    DateTime time() const;

    // Shared helpers (also used by RouteCutForm):
    // C# FormatTime: long time (or "G" when includeDate) + trimmed ".fffffff".
    static QString formatTime(const DateTime& time, bool includeDate);
    // C# Time getter logic: TimeSpan.TryParse, then DateTime.TryParse, else initialTime (UTC result).
    static DateTime parseTime(const QString& text, const DateTime& initialTime);
    // TimeSpan.TryParse emulation for the invariant "g" format ([-][d:]h:mm[:ss] or [-]d).
    static std::optional<TimeSpan> tryParseTimeSpan(const QString& text);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    QLabel* timeLabel_ = nullptr;
    QLineEdit* timeTextbox_ = nullptr;
    QPushButton* ok_ = nullptr;
    QPushButton* cancel_ = nullptr;
    DateTime initialTime_;
    SessionPtr session_;
};

}  // namespace fr::ui
