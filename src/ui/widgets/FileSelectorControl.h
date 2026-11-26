// Port of QuickRoute.Controls.FileSelectorControl: a list of files/urls with Add files / Add urls / Remove buttons.
#pragma once

#include <QString>
#include <QWidget>

#include <vector>

class QListWidget;
class QPushButton;

namespace fr::ui {

class FileSelectorControl : public QWidget {
    Q_OBJECT

public:
    explicit FileSelectorControl(QWidget* parent = nullptr);
    FileSelectorControl(const std::vector<QString>& fileNames, bool allowUrlAdding, QWidget* parent = nullptr);

    const QString& fileDialogTitle() const { return fileDialogTitle_; }
    void setFileDialogTitle(const QString& v) { fileDialogTitle_ = v; }
    // WinForms filter syntax ("Description|*.a;*.b|...") or Qt syntax; converted when the dialog is shown.
    const QString& fileDialogFilter() const { return fileDialogFilter_; }
    void setFileDialogFilter(const QString& v) { fileDialogFilter_ = v; }
    int fileDialogFilterIndex() const { return fileDialogFilterIndex_; }  // 1-based like WinForms
    void setFileDialogFilterIndex(int v) { fileDialogFilterIndex_ = v; }

    std::vector<QString> fileNames() const;

    bool allowUrlAdding() const;
    void setAllowUrlAdding(bool v);

    void addFiles(const std::vector<QString>& fileNames);
    void addFile(const QString& fileName);
    void removeFile(const QString& fileName);

signals:
    void filesChanged();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void initializeComponent();
    void removeFiles(const std::vector<QString>& fileNames);
    void invokeFilesChanged() { emit filesChanged(); }
    void addFileButtonClick();
    void addUrlButtonClick();
    void removeSelectedFiles();
    std::vector<QString> getDuplicateFreeFiles(const std::vector<QString>& fileNamesToAdd) const;

    QListWidget* files_ = nullptr;
    QPushButton* addFileButton_ = nullptr;
    QPushButton* addUrlButton_ = nullptr;
    QPushButton* removeButton_ = nullptr;
    QString fileDialogTitle_;
    QString fileDialogFilter_;
    int fileDialogFilterIndex_ = 0;
    bool allowUrlAdding_ = true;
};

// FastRoute helpers: converts a WinForms file dialog filter ("Desc|*.a;*.b|Desc2|*.c") to Qt name filters
// ("Desc (*.a *.b)") and back.
QStringList winFormsFilterToQtFilters(const QString& filter);

}  // namespace fr::ui
