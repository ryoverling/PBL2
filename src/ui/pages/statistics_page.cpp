#include "statistics_page.h"
#include "ui_statistics_page.h"
#include "widgets/donut_widget.h"
#include "gui_helpers.h"
#include "icons/gui_icons.h"
#include "manager/money_manager.h"

#include <QStyle>
#include <cmath>

StatisticsPage::StatisticsPage(MoneyManager& mm, QWidget *parent)
    : QWidget(parent), ui(new Ui::StatisticsPage), moneyManager(mm) {
    ui->setupUi(this);

    // Thiết lập biểu tượng và đổ bóng cho các thẻ
    ui->lblHeaderIcon->setPixmap(GuiIcons::createStatisticsHeaderIcon(44));
    ui->iconIncomeBadge->setPixmap(GuiIcons::createKpiBadge("income", 44));
    ui->iconExpenseBadge->setPixmap(GuiIcons::createKpiBadge("expense", 44));
    ui->iconNetBadge->setPixmap(GuiIcons::createScaleBadge(44));
    ui->lblIncomeSparkline->setPixmap(GuiIcons::createWaveSparkline(true, 80, 36));
    ui->lblExpenseSparkline->setPixmap(GuiIcons::createWaveSparkline(false, 80, 36));

    UiHelper::applyCardShadow(ui->cardIncome);
    UiHelper::applyCardShadow(ui->cardExpense);
    UiHelper::applyCardShadow(ui->cardNet);
    UiHelper::applyCardShadow(ui->frmChart);
    UiHelper::applyCardShadow(ui->frmDonut);

    ui->tblCategories->horizontalHeader()->hide();
    ui->tblCategories->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    ui->tblCategories->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    ui->tblCategories->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    ui->tblCategories->verticalHeader()->setVisible(false);
    ui->tblCategories->verticalHeader()->setDefaultSectionSize(52);
    ui->tblCategories->setSelectionMode(QAbstractItemView::NoSelection);

    Date today = Date::today();
    ui->monthPicker->setMonthYear(today.month, today.year);

    refreshData();
}

StatisticsPage::~StatisticsPage() { delete ui; }

// Đầu vào là tháng và năm người dùng chọn.
int StatisticsPage::selectedMonth() const { return ui->monthPicker->month(); }
int StatisticsPage::selectedYear() const { return ui->monthPicker->year(); }

void StatisticsPage::on_monthPicker_monthYearChanged(int, int) {
    refreshData();
}

// Dùng cùng một kết quả cho biểu đồ, tổng tháng và so sánh.
void StatisticsPage::refreshData() {
    MonthStat stats[6];
    moneyManager.get6MonthsStats(selectedMonth(), selectedYear(), stats);
    ui->chartWidget->setData(stats);

    const TransactionTotals& current = stats[5].totals;
    updateCards(current);
    updateCategories(current.expense);
    updateComparison(current.expense, stats[4].totals.expense);
}

// Đầu ra gồm các thẻ tổng, mức tăng giảm và chi tiêu theo danh mục.
void StatisticsPage::updateCards(const TransactionTotals& totals) {
    ui->lblTotalIncome->setText(UiHelper::formatMoneyVND(totals.income));
    ui->lblTotalExpense->setText(UiHelper::formatMoneyVND(totals.expense));
    const long long net = totals.income - totals.expense;
    ui->lblNetTotal->setText(UiHelper::formatMoneyVND(net));

    QString state = "zero";
    if (net > 0) {
        state = "positive";
    } else if (net < 0) {
        state = "negative";
    }
    ui->cardNet->setProperty("netState", state);

    ui->cardNet->style()->unpolish(ui->cardNet);
    ui->cardNet->style()->polish(ui->cardNet);
    ui->lblNetTotal->style()->unpolish(ui->lblNetTotal);
    ui->lblNetTotal->style()->polish(ui->lblNetTotal);
}

void StatisticsPage::updateComparison(long long expense, long long previousExpense) {
    ExpenseComparison comparison = StatUtils::compareExpenses(expense, previousExpense);
    QString text = "Chưa có dữ liệu tháng trước";
    if (comparison.canCompare && comparison.diffAmount == 0) text = "Không đổi";
    else if (comparison.canCompare) {
        double pct = std::abs(comparison.diffPercent);
        QString pctStr = pct == std::floor(pct) ? QString::number(static_cast<long long>(pct))
                                                : QString::number(pct, 'f', 1);
        text = QString("%1 %2%").arg(QString::fromStdString(comparison.message), pctStr);
    }
    ui->lblComparison->setText("So với tháng trước: " + text);
}

void StatisticsPage::updateCategories(long long expense) {
    LinkedList<CategoryExpense> categories;
    moneyManager.getExpenseByCategory(selectedMonth(), selectedYear(), categories);
    ui->donutWidget->setData(categories, expense);

    ui->tblCategories->setRowCount(0);
    ui->tblCategories->clearSpans();
    for (int index = 0; index < ui->donutWidget->sliceCount(); ++index) {
        addCategoryRow(index);
    }

    if (categories.isEmpty()) {
        ui->tblCategories->setRowCount(1);
        ui->tblCategories->setSpan(0, 0, 1, 3);
        QTableWidgetItem* empty = new QTableWidgetItem("Chưa có dữ liệu");
        empty->setTextAlignment(Qt::AlignCenter);
        empty->setForeground(QColor("#5B6B8C"));
        ui->tblCategories->setItem(0, 0, empty);
        ui->lblTopCategory->setText("Danh mục chi nhiều nhất: Chưa có dữ liệu");
    } else {
        QString top = QString::fromStdString(categories.getHead()->data.categoryName);
        ui->lblTopCategory->setText("Danh mục chi nhiều nhất: " + UiHelper::getCategoryIcon(top) + " " + top);
    }

    int listHeight = qMin(6, ui->tblCategories->rowCount()) * 52 + 4;
    ui->tblCategories->setFixedHeight(listHeight);
    int contentHeight = qMax(260, listHeight + 96);
    ui->frmDonut->setMinimumHeight(contentHeight + 80);
}

void StatisticsPage::addCategoryRow(int index) {
    int row = ui->tblCategories->rowCount();
    ui->tblCategories->insertRow(row);

    QString rawName = ui->donutWidget->sliceName(index);
    QIcon icon = GuiIcons::createCategoryCircleIcon(rawName, 26);

    QString displayName = rawName;
    if (index == 0) displayName += "  👑";
    QTableWidgetItem* nameItem = new QTableWidgetItem(icon, displayName);
    nameItem->setToolTip(rawName);
    ui->tblCategories->setItem(row, 0, nameItem);

    long long amt = ui->donutWidget->sliceAmount(index);
    QTableWidgetItem* amountItem = new QTableWidgetItem(UiHelper::formatMoneyVND(amt));
    amountItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
    QFont font = amountItem->font();
    font.setBold(true);
    amountItem->setFont(font);
    ui->tblCategories->setItem(row, 1, amountItem);

    int pct = ui->donutWidget->slicePercentage(index);
    QTableWidgetItem* pctItem = new QTableWidgetItem(QString::number(pct) + "%");
    pctItem->setTextAlignment(Qt::AlignCenter);
    pctItem->setForeground(QColor("#5B6B8C"));
    ui->tblCategories->setItem(row, 2, pctItem);
}
