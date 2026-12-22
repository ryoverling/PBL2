#pragma once

#include <QWidget>

struct TransactionTotals;
class MoneyManager;

namespace Ui {
class StatisticsPage;
}

// Trang Thống Kê
class StatisticsPage : public QWidget {
    Q_OBJECT

public:
    explicit StatisticsPage(MoneyManager& mm, QWidget *parent = nullptr);
    ~StatisticsPage();

    void refreshData();
    int selectedMonth() const;
    int selectedYear() const;

private slots:
    void on_monthPicker_monthYearChanged(int month, int year);

private:
    Ui::StatisticsPage *ui;
    MoneyManager& moneyManager;

    void updateCards(const TransactionTotals& totals);
    void updateCategories(long long expense);
    void addCategoryRow(int index);
    void updateComparison(long long expense, long long previousExpense);
};
