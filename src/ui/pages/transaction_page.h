#pragma once

#include <QWidget>
#include "linked_list.h"

class MoneyManager;
class MainWindow;
class QDate;
struct TransactionTotals;
class Transaction;
class QEvent;

namespace Ui {
class TransactionPage;
}

// Trang Quản Lý Giao Dịch
class TransactionPage : public QWidget {
    Q_OBJECT

public:
    explicit TransactionPage(MoneyManager& mm, MainWindow& mainWin);
    ~TransactionPage();

    void refreshData();
    void filterByDate(const QDate& date);

protected:
    void resizeEvent(QResizeEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private slots:
    void on_tblTransactions_itemSelectionChanged();
    void on_btnQuickAll_clicked();
    void on_btnQuickThisMonth_clicked();
    void on_btnQuickLastMonth_clicked();
    void on_btnQuickSevenDays_clicked();
    void on_btnResetFilter_clicked();
    void on_dteFrom_dateChanged(const QDate& date);
    void on_dteTo_dateChanged(const QDate& date);
    void on_cboType_currentIndexChanged(int index);
    void on_cboWallet_currentIndexChanged(int index);
    void on_cboCategory_currentIndexChanged(int index);
    void on_edtKeyword_textChanged(const QString &text);

    void on_btnAdd_clicked();
    void on_btnEdit_clicked();
    void on_btnDelete_clicked();

private:
    Ui::TransactionPage *ui;
    MoneyManager& moneyManager;
    MainWindow& mainWindow;

    void initHeaderAndActions();
    void initSummaryCards();
    void initTableAndFilters();
    void loadWalletFilter();
    void loadCategoryFilter();

    int getSelectedTxId();
    bool loadFilteredTransactions(LinkedList<Transaction*>& list);
    void clearQuickFilterChip();
    void applyQuickDateRange(const QDate& from, const QDate& to);
    void resetDates();

    void populateTable();
    void updateSummary(const TransactionTotals& totals);
    void showEmptyTable(bool dateInvalid);
    void addTxRow(const Transaction* tx);
    void updateColumnWidths();
};
