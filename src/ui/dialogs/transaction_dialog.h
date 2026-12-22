#pragma once

#include <QDialog>
#include <string>
#include "model/category.h"
#include "model/transaction.h"

class MoneyManager;

namespace Ui {
class TransactionDialog;
}

// Hộp thoại Thêm và Sửa Giao Dịch
class TransactionDialog : public QDialog {
    Q_OBJECT

public:
    explicit TransactionDialog(MoneyManager& mm, int txId = -1, QWidget *parent = nullptr);
    ~TransactionDialog() override;

    // Áp dụng dữ liệu đã xác nhận vào MoneyManager. Trang gọi sẽ lưu tệp và làm mới.
    bool applyChanges() const;

private slots:
    void on_cboCategory_editTextChanged(const QString &text);
    void on_btnSave_clicked();
    void on_btnCancel_clicked();
    void validateLiveInput();

private:
    Ui::TransactionDialog *ui;
    MoneyManager& moneyManager;
    int editingTxId;
    std::string resolvedCategoryName;

    TransactionType getType() const;
    CategoryType getCategoryType() const;
    long long getAmount() const;
    Date getDate() const;
    int getWalletId() const;
    std::string getNote() const;
    Transaction* createTransaction(int id) const;

    void updateSegmentedStyle();
    void onTypeChanged();
    void loadWallets();
    void loadCategories();
    void setupEditData(const Transaction* tx);
    const Category* findCategory(const QString& name) const;
    bool validateInputFields(const QString& categoryName);
};
