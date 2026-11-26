// Port of QuickRoute.UI.Forms.ExceptionMessageBox: error message with expandable details.
#pragma once

#include <QDialog>

#include <exception>

class QLabel;
class QPlainTextEdit;
class QPushButton;

namespace fr::ui {

class ExceptionMessageBox : public QDialog {
    Q_OBJECT
public:
    // C# ExceptionMessageBox(string title, Exception exception). fr::Exception messages are used as is.
    ExceptionMessageBox(const QString& title, const std::exception& exception, QWidget* parent = nullptr);
    // FastRoute: C++ exceptions carry no stack trace, so callers may pass additional details explicitly.
    ExceptionMessageBox(const QString& title, const QString& message, const QString& details = QString(),
                        QWidget* parent = nullptr);

    QString message() const;
    QString details() const;
    bool stackTraceVisible() const;
    void setStackTraceVisible(bool visible);

protected:
    void resizeEvent(QResizeEvent* e) override;

private:
    void init(const QString& title, const QString& message, const QString& details);
    void showStackTraceClicked();
    void hideStackTraceClicked();

    static constexpr int HeightWhenStackTraceHidden = 145;
    int heightWhenStackTraceVisible_ = 420;
    QPlainTextEdit* stackTrace_ = nullptr;
    QPushButton* showStackTrace_ = nullptr;
    QPushButton* hideStackTrace_ = nullptr;
    QPushButton* ok_ = nullptr;
    QLabel* errorMessage_ = nullptr;
};

}  // namespace fr::ui
