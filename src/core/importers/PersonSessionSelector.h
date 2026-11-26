// Port of QuickRoute.BusinessEntities.Importers.Polar.ProTrainer.PersonSessionSelector (Form -> QDialog).
#pragma once

#include "core/importers/ImportersFwd.h"

#include <QDialog>

#include <vector>

class QComboBox;
class QLabel;
class QPushButton;

namespace fr::importers {

class PersonSessionSelector : public QDialog {
    Q_OBJECT
public:
    explicit PersonSessionSelector(const std::vector<PolarPersonPtr>& persons, QWidget* parent = nullptr);

    const std::vector<PolarPersonPtr>& persons() const { return persons_; }
    void setPersons(const std::vector<PolarPersonPtr>& v);

    // nullptr if no session is selected.
    PolarSessionPtr selectedSession() const;

private:
    void initializeComponent();
    void personsComboBoxSelectedIndexChanged();
    void okClick();

    QPushButton* ok_ = nullptr;
    QLabel* personLabel_ = nullptr;
    QComboBox* personsComboBox_ = nullptr;
    QPushButton* cancel_ = nullptr;
    QComboBox* sessionsComboBox_ = nullptr;
    QLabel* sessionLabel_ = nullptr;
    std::vector<PolarPersonPtr> persons_;
};

}  // namespace fr::importers
