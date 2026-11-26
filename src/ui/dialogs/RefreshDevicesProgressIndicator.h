// Port of QuickRoute.UI.Forms.RefreshDevicesProgressIndicator: progress dialog shown while
// SupportedImportFormatManager refreshes the GPS devices on its worker thread.
// Usage: SupportedImportFormatManager::startRefreshGPSDevices(); RefreshDevicesProgressIndicator d; d.exec();
#pragma once

#include <QDialog>
#include <QString>

#include <cstddef>

class QLabel;
class QProgressBar;
class QPushButton;

namespace fr::ui {

class RefreshDevicesProgressIndicator : public QDialog {
    Q_OBJECT

public:
    explicit RefreshDevicesProgressIndicator(QWidget* parent = nullptr);
    ~RefreshDevicesProgressIndicator() override;

    // GUI-thread handlers (public for tests; the manager's events are marshalled here).
    void refreshProgressChanged(const QString& message, int percent);
    void refreshCompleted();

    QString statusText() const;
    int progressValue() const;

private:
    void initializeComponent();

    QLabel* status_ = nullptr;
    QProgressBar* progressBar_ = nullptr;
    QPushButton* cancel_ = nullptr;
    size_t progressToken_ = 0;
    size_t completedToken_ = 0;
};

}  // namespace fr::ui
