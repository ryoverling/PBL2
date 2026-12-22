#pragma once

#include <string>
#include "model/user.h"
#include "model/wallet.h"
#include "model/category.h"
#include "model/transaction.h"
#include "user_manager.h"
#include "wallet_manager.h"
#include "category_manager.h"
#include "transaction_manager.h"
#include "utils.h"

// Phối hợp giữa tài khoản, ví, danh mục và giao dịch.
class MoneyManager {
private:
    UserManager userManager;
    std::string currentUsername;
    WalletManager walletManager;
    CategoryManager categoryManager;
    TransactionManager transactionManager;
    void clearAll();

public:
    MoneyManager() = default;
    ~MoneyManager() = default;

    // Tắt copy constructor và copy assignment
    MoneyManager(const MoneyManager&) = delete;
    MoneyManager& operator=(const MoneyManager&) = delete;

    // Quản lý và xác thực người dùng qua UserManager
    bool loadUsers(const std::string& baseDataDir);
    bool saveUsers(const std::string& baseDataDir) const;

    bool login(const std::string& username, const std::string& password);
    RegisterResult registerUser(const std::string& username, const std::string& password,
                                const std::string& name, const std::string& baseDataDir);
    bool changePassword(const std::string& username, const std::string& oldPassword, const std::string& newPassword);
    void logout();

    const std::string& getCurrentUsername() const;

    // Lấy đường dẫn thư mục dữ liệu của người dùng: <baseDataDir>/<username>
    static std::string getUserDataDir(const std::string& baseDataDir, const std::string& username);

    // Đọc / Ghi toàn bộ dữ liệu từ thư mục người dùng (userDir)
    bool loadAll(const std::string& userDir);
    bool saveAll(const std::string& userDir) const;

    // Nghiệp vụ Ví tiền
    bool addWallet(const std::string& name, WalletType type, long long initialBalance);
    bool updateWallet(int id, const std::string& name, WalletType type);
    bool deleteWallet(int id);

    // Nghiệp vụ Giao dịch: nhận tên danh mục + loại, tự kiểm tra tính hợp lệ trước khi tạo danh mục
    bool addTransaction(Transaction* tx, const std::string& categoryName, CategoryType categoryType);

    bool updateTransaction(int id, long long newAmount, const Date& newDate,
                           const std::string& newNote, int newWalletId,
                           const std::string& newCategoryName, CategoryType newCatType);

    bool deleteTransaction(int id);

    // Kiểm tra tính hợp lệ số dư trước khi thêm / sửa / xóa (cho UI hiển thị cảnh báo chi tiết):
    BalanceValidationResult validateAddTransaction(const Transaction& tx) const;
    BalanceValidationResult validateUpdateTransaction(int id, long long newAmount, const Date& newDate,
                                                       int newWalletId) const;
    BalanceValidationResult validateDeleteTransaction(int id) const;

    // Thống kê thu / chi
    TransactionTotals getMonthlyTotals(int month, int year) const;
    void get6MonthsStats(int endMonth, int endYear, MonthStat outStats[6]) const;
    void getExpenseByCategory(int month, int year, LinkedList<CategoryExpense>& outList) const;
    DailyExpenseList getExpenseByDay(int month, int year) const;

    // Dữ liệu cho giao diện: lọc và sắp ngày giảm dần trong core.
    bool getFilteredTransactions(LinkedList<Transaction*>& result,
                                 const Date& from = Date(0, 0, 0), const Date& to = Date(0, 0, 0),
                                 int walletId = 0, int categoryId = 0, int type = 0) const;

    // Truy cập các danh sách để hiển thị trên giao diện.
    const WalletManager& getWalletManager() const;

    const CategoryManager& getCategoryManager() const;

    const TransactionManager& getTransactionManager() const;
};
