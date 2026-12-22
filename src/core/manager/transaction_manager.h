#pragma once

#include <string>
#include "model/transaction.h"
#include "model/wallet.h"
#include "model/category.h"
#include "linked_list.h"

// Enum mã lỗi chuẩn hóa cho kiểm tra số dư và nghiệp vụ giao dịch
enum class ValidationErrorCode {
    NONE = 0,
    INSUFFICIENT_FUNDS,
    WOULD_GO_NEGATIVE_ON_DATE,
    WALLET_ALREADY_NEGATIVE,
    INVALID_AMOUNT
};

// Kết quả kiểm tra tính toàn vẹn số dư ví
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

// Quản lý danh sách Giao dịch (không phụ thuộc WalletManager hay CategoryManager)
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

    // Tắt copy constructor và copy assignment
    TransactionManager(const TransactionManager&) = delete;
    TransactionManager& operator=(const TransactionManager&) = delete;

    // Sinh ID tự tăng tiếp theo = max(id) + 1, rỗng thì là 1
    int getNextId() const;

    // Tính số dư ban đầu của ví dựa trên số dư hiện tại và toàn bộ lịch sử giao dịch:
    long long getWalletInitialBalance(int walletId, long long currentBalance) const;

    // Kiểm tra mô phỏng xem chuỗi giao dịch của một ví có bao giờ rơi vào số dư âm hay không:
    BalanceValidationResult validateWalletTimeline(
        int walletId,
        long long initialBalance,
        const LinkedList<Transaction*>& simulatedTxList,
        const std::string& walletName = "",
        const Transaction* removed = nullptr,
        const Transaction* added = nullptr) const;

    // Các hàm kiểm tra nghiệp vụ độc lập:
    BalanceValidationResult validateAdd(const Transaction* tx, const Wallet* wallet) const;
    BalanceValidationResult validateUpdate(int id, long long newAmount, const Date& newDate,
                                           int newWalletId, const Wallet* oldWallet, const Wallet* newWallet) const;
    BalanceValidationResult validateDelete(int id, const Wallet* wallet) const;

    // Thêm giao dịch: kiểm tra hợp lệ, kiểm tra không âm ví, cập nhật số dư, lưu danh sách
    bool addTransaction(Transaction* tx, Wallet* wallet, const Category* category);

    // Sửa giao dịch: hoàn tiền ví cũ, áp tiền ví mới, cập nhật thông tin
    bool updateTransaction(int id, long long newAmount, const Date& newDate,
                           const std::string& newNote, int newWalletId, int newCategoryId,
                           Wallet* oldWallet, Wallet* newWallet, const Category* newCategory);

    // Xóa giao dịch: đảo ngược số dư ví đúng chiều và giải phóng bộ nhớ
    bool deleteTransaction(int id, Wallet* wallet);

    // Tìm kiếm giao dịch theo ID
    Transaction* findById(int id);
    const Transaction* findById(int id) const;

    // Kiểm tra xem một ví có đang được sử dụng trong giao dịch nào không
    bool isWalletUsed(int walletId) const;

    // Kết quả chỉ mượn con trỏ từ transactions. Không delete phần tử trong outResult.
    // Lọc rồi sắp xếp ngày mới nhất trước bằng Selection Sort.
    void filterTransactions(LinkedList<Transaction*>& outResult,
                            const Date& fromDate, const Date& toDate,
                            int walletId, int categoryId, int type) const;

    // Xóa sạch toàn bộ giao dịch và delete từng con trỏ
    void clear();

    // Truy xuất danh sách giao dịch
    LinkedList<Transaction*>& getTransactions();
    const LinkedList<Transaction*>& getTransactions() const;
};
