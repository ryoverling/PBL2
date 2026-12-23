#pragma once

#include <QDialog>
#include <string>
#include "model/wallet.h"

class MoneyManager;

namespace Ui {
class WalletDialog;
}

// Hộp thoại thêm hoặc sửa ví.
class WalletDialog : public QDialog {
    Q_OBJECT

public:
    explicit WalletDialog(const MoneyManager& mm, int id = -1, QWidget* parent = nullptr);
    ~WalletDialog();

    // Kết quả nhập ví được trang Ví lấy sau khi người dùng bấm Lưu.
    std::string getName() const { return walletName; }
    WalletType getType() const { return walletType; }
    long long getBalance() const { return balance; }

private slots:
    void on_btnSave_clicked();
    void on_btnCancel_clicked();
    void on_cboType_currentIndexChanged(int index);

private:
    Ui::WalletDialog* ui;
    const MoneyManager& moneyManager;
    int walletId;

    std::string walletName;
    WalletType walletType;
    long long balance;

    void setupMode();
    void setupExistingWallet();
};
