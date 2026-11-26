// Port of QuickRoute.BusinessEntities.Importers.SessionSelector (WinForms Form -> QDialog).
// The original bound a List<object> and displayed object.ToString(); here the display strings are passed and
// the selection is returned as an index into them (plus the selected text, which is what TCXImporter used).
#pragma once

#include <QDialog>
#include <QStringList>

class QComboBox;
class QLabel;
class QPushButton;

namespace fr::importers {

class SessionSelector : public QDialog {
    Q_OBJECT
public:
    explicit SessionSelector(QWidget* parent = nullptr);

    const QStringList& sessions() const { return sessions_; }
    // Fills the combo box and widens the dialog to fit the longest item (like the original).
    void setSessions(const QStringList& v);

    // SelectedSession.ToString(); empty if nothing is selected.
    QString selectedSession() const;
    void setSelectedSession(const QString& v);
    int selectedIndex() const;
    void setSelectedIndex(int index);

private:
    void initializeComponent();

    QPushButton* ok_ = nullptr;
    QLabel* activityLabel_ = nullptr;
    QComboBox* sessionsComboBox_ = nullptr;
    QPushButton* cancel_ = nullptr;
    QStringList sessions_;
};

}  // namespace fr::importers
