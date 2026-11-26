// Port of QuickRoute.UI.Forms.AboutBox, rebranded for FastRoute.
#pragma once

#include <QDialog>

namespace fr::ui {

class AboutBox : public QDialog {
    Q_OBJECT
public:
    explicit AboutBox(QWidget* parent = nullptr);

    // "Major.Minor[.Build]" of QCoreApplication::applicationVersion() (Build only when > 0), like the original.
    static QString formattedVersion();
};

}  // namespace fr::ui
