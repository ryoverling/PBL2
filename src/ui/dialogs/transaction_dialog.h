#pragma once

#include <QDialog>
#include "model/category.h"
#include "model/transaction.h"

class MoneyManager;
class Wallet;

namespace Ui {
class TransactionDialog;
}

// Hộp thoại nhận dữ liệu và hiển thị lỗi. Chỉ trả kết quả khi người dùng bấm Lưu.
class TransactionDialog : public QDialog {
    Q_OBJECT

public:
    explicit TransactionDialog(const MoneyManager& mm, int txId = -1, QWidget* parent = nullptr);
    ~TransactionDialog() override;
    const TransactionInput& getInput() const { return input; }

private slots:
    void on_cboCategory_editTextChanged(const QString &text);
    void on_btnSave_clicked();
    void on_btnCancel_clicked();
    void validateLiveInput();

private:
    Ui::TransactionDialog *ui;
    const MoneyManager& moneyManager;
    TransactionInput input;

    void loadWallets();
    void loadCategories();
    void setupEditData(const Transaction* tx);
    TransactionType getType() const;
    CategoryType getCategoryType() const;
    long long getAmount() const;
    int getWalletId() const;
    const Category* findCategory(const QString& name) const;
    void readInput();
    bool validateInputFields();

    void onTypeChanged();
    void updateSegmentedStyle();
    void showBalance(const Wallet* wallet, long long balance, long long amount, bool isExpense);
};
