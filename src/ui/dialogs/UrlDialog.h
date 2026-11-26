// Port of QuickRoute.Controls.Forms.UrlDialog ("Add urls").
#pragma once

#include <QDialog>
#include <QString>

#include <vector>

class QPlainTextEdit;

namespace fr::ui {

class UrlDialog : public QDialog {
    Q_OBJECT
public:
    explicit UrlDialog(QWidget* parent = nullptr);

    // One url per non-empty line; "http://" is prepended unless the line starts with "http" or "ftp".
    std::vector<QString> urls() const;
    void setUrls(const std::vector<QString>& value);

protected:
    void showEvent(QShowEvent* e) override;

private:
    QPlainTextEdit* urls_ = nullptr;
};

}  // namespace fr::ui
