#pragma once

#include <string>
#include "model/transaction.h"
#include "model/wallet.h"
#include "model/category.h"
#include "linked_list.h"
// Các lỗi có thể gặp khi kiểm tra số dư.
enum class ValidationErrorCode {
    NONE = 0,
    INSUFFICIENT_FUNDS,
    WOULD_GO_NEGATIVE_ON_DATE,
    WALLET_ALREADY_NEGATIVE,
    INVALID_AMOUNT
};

// Trả về kết quả kiểm tra để giao diện báo lý do và số tiền còn thiếu.
struct BalanceValidationResult {
    bool isValid = true;
    ValidationErrorCode errorCode = ValidationErrorCode::NONE;
    long long availableBalance = 0;
    long long requiredAmount = 0;
    long long shortfall = 0;
    Date violationDate{0, 0, 0};
    std::string walletName;
    std::string errorMessage;
};

// Quản lý giao dịch và cập nhật số dư của từng ví.
class TransactionManager {
private:
    LinkedList<Transaction*> transactions;

    // Mô phỏng trên một ví. Con trỏ rỗng nếu không có giao dịch cần bỏ hoặc thêm.
    BalanceValidationResult validateChange(const Wallet& wallet, const Transaction* removed,
                                           const Transaction* added) const;

    // Đảo tác động lên ví khi sửa hoặc xóa giao dịch.
    static void applyToWallet(const Transaction* tx, Wallet* wallet, bool isReverse);
    static void applyUpdatedFields(Transaction* tx, long long amount, const Date& date,
                                   const std::string& note, int walletId, int categoryId,
                                   Wallet* oldWallet, Wallet* newWallet);

public:
    TransactionManager() = default;
    ~TransactionManager();

    // Tránh giải phóng cùng một giao dịch hai lần khi sao chép.
    TransactionManager(const TransactionManager&) = delete;
    TransactionManager& operator=(const TransactionManager&) = delete;

    void clear();

    // Tra cứu giao dịch và kiểm tra ví đang dùng.
    int getNextId() const;
    Transaction* findById(int id);
    const Transaction* findById(int id) const;
    bool isWalletUsed(int walletId) const;

    // Từ số dư hiện tại, tính lại số dư trước giao dịch đầu tiên.
    long long getWalletInitialBalance(int walletId, long long currentBalance) const;

    // Duyệt theo ngày để tìm thời điểm số dư bắt đầu âm.
    BalanceValidationResult validateWalletTimeline(
        int walletId,
        long long initialBalance,
        const LinkedList<Transaction*>& simulatedTxList,
        const std::string& walletName = "",
        const Transaction* removed = nullptr,
        const Transaction* added = nullptr) const;

    // Kiểm tra trước khi thay đổi dữ liệu.
    BalanceValidationResult validateAdd(const Transaction* tx, const Wallet* wallet) const;
    BalanceValidationResult validateUpdate(int id, long long newAmount, const Date& newDate,
                                           int newWalletId, const Wallet* oldWallet, const Wallet* newWallet) const;
    BalanceValidationResult validateDelete(int id, const Wallet* wallet) const;

    // Thêm thành công thì TransactionManager chịu trách nhiệm giải phóng giao dịch.
    bool addTransaction(Transaction* tx, Wallet* wallet, const Category* category);

    // Khi sửa, bỏ tác động của giao dịch cũ trước khi tính số dư mới.
    bool updateTransaction(int id, long long newAmount, const Date& newDate,
                           const std::string& newNote, int newWalletId, int newCategoryId,
                           Wallet* oldWallet, Wallet* newWallet, const Category* newCategory);
    bool deleteTransaction(int id, Wallet* wallet);

    // Kết quả xếp theo ngày mới nhất và chỉ mượn con trỏ từ danh sách gốc.
    void filterTransactions(LinkedList<Transaction*>& outResult,
                            const Date& fromDate, const Date& toDate,
                            int walletId, int categoryId, int type) const;

    LinkedList<Transaction*>& getTransactions();
    const LinkedList<Transaction*>& getTransactions() const;
};
