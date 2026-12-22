#pragma once

#include <QDialog>
#include "model/budget_plan.h"

class QLineEdit;
class QPushButton;
class QVBoxLayout;

class PlanDialog : public QDialog {
    Q_OBJECT

public:
    explicit PlanDialog(const BudgetPlan& initialPlan, QWidget* parent = nullptr);
    ~PlanDialog() override = default;

    BudgetPlan getPlan() const { return m_plan; }

private slots:
    void onSaveClicked();
    void onDeleteClicked();

private:
    void setupUi();
    void setupBudgetGroup(QVBoxLayout* mainLayout);
    void setupGoalGroup(QVBoxLayout* mainLayout);
    void setupActionButtons(QVBoxLayout* mainLayout);

    BudgetPlan m_plan;
    QLineEdit* edtBudget = nullptr;
    QLineEdit* edtGoalName = nullptr;
    QLineEdit* edtCurrentSaved = nullptr;
    QLineEdit* edtTargetAmount = nullptr;
    QLineEdit* edtTargetDate = nullptr;

    QPushButton* btnDelete = nullptr;
    QPushButton* btnCancel = nullptr;
    QPushButton* btnSave = nullptr;
};
