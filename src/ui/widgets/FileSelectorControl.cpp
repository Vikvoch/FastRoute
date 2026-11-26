#include "ui/widgets/FileSelectorControl.h"

#include "core/FileFormatManager.h"
#include "ui/dialogs/UrlDialog.h"
#include "ui/widgets/DragDropManager.h"

#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QListWidget>
#include <QMimeData>
#include <QPushButton>
#include <QRegularExpression>
#include <QVBoxLayout>

#include <algorithm>

namespace fr::ui {

QStringList winFormsFilterToQtFilters(const QString& filter) {
    QStringList result;
    if (filter.isEmpty()) return result;
    if (!filter.contains('|')) {  // already Qt syntax
        return filter.split(";;", Qt::SkipEmptyParts);
    }
    const QStringList parts = filter.split('|');
    static const QRegularExpression trailingPatterns(R"(\s*\([^()]*\)\s*$)");
    for (int i = 0; i + 1 < parts.size(); i += 2) {
        QString description = parts[i];
        description.remove(trailingPatterns);
        QStringList patterns;
        for (const QString& p : parts[i + 1].split(';', Qt::SkipEmptyParts)) patterns << p.trimmed();
        result << description.trimmed() + " (" + patterns.join(' ') + ")";
    }
    return result;
}

FileSelectorControl::FileSelectorControl(QWidget* parent) : QWidget(parent) { initializeComponent(); }

FileSelectorControl::FileSelectorControl(const std::vector<QString>& fileNames, bool allowUrlAdding, QWidget* parent)
    : FileSelectorControl(parent) {
    addFiles(fileNames);
    setAllowUrlAdding(allowUrlAdding);
}

void FileSelectorControl::initializeComponent() {
    files_ = new QListWidget(this);
    files_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    files_->setAcceptDrops(true);
    files_->viewport()->setAcceptDrops(true);
    files_->setDragDropMode(QAbstractItemView::DropOnly);
    files_->installEventFilter(this);
    files_->viewport()->installEventFilter(this);

    addFileButton_ = new QPushButton(tr("Add &files..."), this);
    addUrlButton_ = new QPushButton(tr("Add &urls..."), this);
    removeButton_ = new QPushButton(tr("&Remove"), this);
    for (QPushButton* b : {addFileButton_, addUrlButton_, removeButton_}) {
        b->setMinimumWidth(103);
        b->setAutoDefault(false);
    }

    auto* buttons = new QVBoxLayout;
    buttons->setContentsMargins(0, 0, 0, 0);
    buttons->setSpacing(6);
    buttons->addWidget(addFileButton_);
    buttons->addWidget(addUrlButton_);
    buttons->addWidget(removeButton_);
    buttons->addStretch();

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(3);
    layout->addWidget(files_, 1);
    layout->addLayout(buttons);

    connect(addFileButton_, &QPushButton::clicked, this, &FileSelectorControl::addFileButtonClick);
    connect(addUrlButton_, &QPushButton::clicked, this, &FileSelectorControl::addUrlButtonClick);
    connect(removeButton_, &QPushButton::clicked, this, &FileSelectorControl::removeSelectedFiles);
    resize(414, 138);
}

std::vector<QString> FileSelectorControl::fileNames() const {
    std::vector<QString> list;
    for (int i = 0; i < files_->count(); i++) list.push_back(files_->item(i)->text());
    return list;
}

bool FileSelectorControl::allowUrlAdding() const { return allowUrlAdding_; }

void FileSelectorControl::setAllowUrlAdding(bool v) {
    allowUrlAdding_ = v;
    addUrlButton_->setVisible(v);
}

void FileSelectorControl::addFiles(const std::vector<QString>& fileNames) {
    for (const QString& f : fileNames) files_->addItem(f);
    invokeFilesChanged();
}

void FileSelectorControl::removeFiles(const std::vector<QString>& fileNames) {
    for (const QString& f : fileNames) {
        // ListBox.Items.Remove removes the first matching item.
        for (int i = 0; i < files_->count(); i++) {
            if (files_->item(i)->text() == f) {
                delete files_->takeItem(i);
                break;
            }
        }
    }
    invokeFilesChanged();
}

void FileSelectorControl::addFile(const QString& fileName) { addFiles({fileName}); }

void FileSelectorControl::removeFile(const QString& fileName) { removeFiles({fileName}); }

void FileSelectorControl::addFileButtonClick() {
    QFileDialog dialog(this, fileDialogTitle_);
    dialog.setFileMode(QFileDialog::ExistingFiles);
    const QStringList filters = winFormsFilterToQtFilters(fileDialogFilter_);
    if (!filters.isEmpty()) {
        dialog.setNameFilters(filters);
        const int index = std::clamp(fileDialogFilterIndex_ - 1, 0, static_cast<int>(filters.size()) - 1);
        dialog.selectNameFilter(filters[index]);
    }
    if (dialog.exec() == QDialog::Accepted) {
        std::vector<QString> selected;
        for (const QString& f : dialog.selectedFiles()) selected.push_back(QDir::toNativeSeparators(f));
        addFiles(getDuplicateFreeFiles(selected));
    }
}

void FileSelectorControl::addUrlButtonClick() {
    UrlDialog urlDialog(this);
    if (urlDialog.exec() == QDialog::Accepted) {
        addFiles(getDuplicateFreeFiles(urlDialog.urls()));
    }
}

void FileSelectorControl::removeSelectedFiles() {
    std::vector<QString> list;
    for (QListWidgetItem* item : files_->selectedItems()) list.push_back(item->text());
    removeFiles(list);
}

std::vector<QString> FileSelectorControl::getDuplicateFreeFiles(const std::vector<QString>& fileNamesToAdd) const {
    const std::vector<QString> existing = fileNames();
    std::vector<QString> list;
    for (const QString& f : fileNamesToAdd) {
        if (std::find(existing.begin(), existing.end(), f) == existing.end()) list.push_back(f);
    }
    return list;
}

bool FileSelectorControl::eventFilter(QObject* watched, QEvent* event) {
    if (watched == files_ && event->type() == QEvent::KeyPress) {
        if (static_cast<QKeyEvent*>(event)->key() == Qt::Key_Delete) {
            removeSelectedFiles();
            return true;
        }
    } else if (watched == files_->viewport() || watched == files_) {
        if (event->type() == QEvent::DragEnter || event->type() == QEvent::DragMove) {
            auto* e = static_cast<QDragMoveEvent*>(event);
            e->setDropAction(Qt::MoveAction);
            e->accept();
            return true;
        }
        if (event->type() == QEvent::Drop) {
            auto* e = static_cast<QDropEvent*>(event);
            DragDropManager dragDropManager;
            const std::vector<QString> droppedFileNames =
                dragDropManager.getDroppedFileNames(e->mimeData(), FileFormatManager::getQuickRouteFileExtensions());
            if (!droppedFileNames.empty()) addFiles(droppedFileNames);
            e->acceptProposedAction();
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

}  // namespace fr::ui
