#include "plan_dialog.h"
#include "gui_helpers.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QGroupBox>

PlanDialog::PlanDialog(const BudgetPlan& initialPlan, QWidget* parent)
    : QDialog(parent), m_plan(initialPlan) {
    setWindowTitle("Kế hoạch & Mục tiêu tài chính");
    resize(460, 480);
    UiHelper::setupWindowTheme(this);
    setupUi();
}

void PlanDialog::setupUi() {
    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(24, 20, 24, 20);
    mainLayout->setSpacing(16);

    QLabel* lblTitle = new QLabel("Thiết lập Kế hoạch tháng này", this);
    lblTitle->setObjectName("lblPlanDialogTitle");
    mainLayout->addWidget(lblTitle);

    setupBudgetGroup(mainLayout);
    setupGoalGroup(mainLayout);
    setupActionButtons(mainLayout);

    connect(btnCancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(btnSave, &QPushButton::clicked, this, &PlanDialog::onSaveClicked);
    connect(btnDelete, &QPushButton::clicked, this, &PlanDialog::onDeleteClicked);
}

void PlanDialog::setupBudgetGroup(QVBoxLayout* mainLayout) {
    QGroupBox* grpBudget = new QGroupBox("Hạn mức ngân sách chi tiêu tháng", this);
    grpBudget->setObjectName("grpBudget");
    QFormLayout* budgetLayout = new QFormLayout(grpBudget);
    budgetLayout->setContentsMargins(14, 16, 14, 14);
    budgetLayout->setSpacing(10);

    edtBudget = new QLineEdit(this);
    edtBudget->setFixedHeight(38);
    edtBudget->setPlaceholderText("VD: 10000000");
    if (m_plan.monthlyBudget > 0) {
        edtBudget->setText(QString::number(m_plan.monthlyBudget));
    }
    budgetLayout->addRow("Ngân sách (đ):", edtBudget);
    mainLayout->addWidget(grpBudget);
}

void PlanDialog::setupGoalGroup(QVBoxLayout* mainLayout) {
    QGroupBox* grpGoal = new QGroupBox("Mục tiêu tiết kiệm", this);
    grpGoal->setObjectName("grpGoal");
    QFormLayout* goalLayout = new QFormLayout(grpGoal);
    goalLayout->setContentsMargins(14, 16, 14, 14);
    goalLayout->setSpacing(10);

    edtGoalName = new QLineEdit(this);
    edtGoalName->setFixedHeight(38);
    edtGoalName->setPlaceholderText("VD: Quỹ khẩn cấp, Mua laptop...");
    edtGoalName->setText(QString::fromStdString(m_plan.goalName));

    edtCurrentSaved = new QLineEdit(this);
    edtCurrentSaved->setFixedHeight(38);
    edtCurrentSaved->setPlaceholderText("VD: 2000000");
    if (m_plan.currentSaved > 0) {
        edtCurrentSaved->setText(QString::number(m_plan.currentSaved));
    }

    edtTargetAmount = new QLineEdit(this);
    edtTargetAmount->setFixedHeight(38);
    edtTargetAmount->setPlaceholderText("VD: 15000000");
    if (m_plan.targetAmount > 0) {
        edtTargetAmount->setText(QString::number(m_plan.targetAmount));
    }

    edtTargetDate = new QLineEdit(this);
    edtTargetDate->setFixedHeight(38);
    edtTargetDate->setPlaceholderText("VD: 12/2026");
    edtTargetDate->setText(QString::fromStdString(m_plan.targetDate));

    goalLayout->addRow("Tên mục tiêu:", edtGoalName);
    goalLayout->addRow("Đã tiết kiệm (đ):", edtCurrentSaved);
    goalLayout->addRow("Số tiền mục tiêu (đ):", edtTargetAmount);
    goalLayout->addRow("Hạn dự kiến:", edtTargetDate);
    mainLayout->addWidget(grpGoal);
}

void PlanDialog::setupActionButtons(QVBoxLayout* mainLayout) {
    QHBoxLayout* footerLayout = new QHBoxLayout();
    footerLayout->setSpacing(10);

    btnDelete = new QPushButton("Xóa kế hoạch", this);
    btnDelete->setFixedHeight(40);
    btnDelete->setCursor(Qt::PointingHandCursor);
    btnDelete->setProperty("role", "danger-outline");
    btnDelete->setVisible(m_plan.hasPlan());

    btnCancel = new QPushButton("Hủy", this);
    btnCancel->setFixedHeight(40);
    btnCancel->setMinimumWidth(80);
    btnCancel->setCursor(Qt::PointingHandCursor);
    btnCancel->setProperty("role", "secondary");

    btnSave = new QPushButton("Lưu kế hoạch", this);
    btnSave->setFixedHeight(40);
    btnSave->setMinimumWidth(110);
    btnSave->setCursor(Qt::PointingHandCursor);
    btnSave->setProperty("role", "primary");

    footerLayout->addWidget(btnDelete);
    footerLayout->addStretch(1);
    footerLayout->addWidget(btnCancel);
    footerLayout->addWidget(btnSave);
    mainLayout->addLayout(footerLayout);
}

// Ô trống, số âm hoặc chữ đều được tính là 0 đồng.
static long long readAmount(const QLineEdit* field) {
    bool valid = false;
    const long long amount = field->text().trimmed().toLongLong(&valid);
    return valid && amount >= 0 ? amount : 0;
}

// Trả kế hoạch cho trang Tổng quan sau khi người dùng bấm Lưu.
void PlanDialog::onSaveClicked() {
    const std::string goalName = edtGoalName->text().trimmed().toStdString();
    const std::string targetDate = edtTargetDate->text().trimmed().toStdString();
    if (goalName.find_first_of("|\r\n") != std::string::npos ||
        targetDate.find_first_of("|\r\n") != std::string::npos) {
        UiHelper::showError(this, "Thông tin kế hoạch không được chứa dấu | hoặc ký tự xuống dòng.");
        edtGoalName->setFocus();
        return;
    }

    m_plan.monthlyBudget = readAmount(edtBudget);
    m_plan.goalName = goalName;
    m_plan.currentSaved = readAmount(edtCurrentSaved);
    m_plan.targetAmount = readAmount(edtTargetAmount);
    m_plan.targetDate = targetDate;
    accept();
}

void PlanDialog::onDeleteClicked() {
    if (UiHelper::askConfirmation(this, "Xác nhận xóa", "Bạn có chắc chắn muốn xóa kế hoạch và mục tiêu này?")) {
        m_plan = BudgetPlan();
        accept();
    }
}
