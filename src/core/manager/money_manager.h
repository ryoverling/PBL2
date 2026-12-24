#pragma once

#include <string>
#include "model/budget_plan.h"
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
    BudgetPlan currentPlan;

    void clearAll();

public:
    MoneyManager() = default;
    ~MoneyManager() = default;

    // Không sao chép bộ quản lý vì nó giữ các con trỏ giao dịch.
    MoneyManager(const MoneyManager&) = delete;
    MoneyManager& operator=(const MoneyManager&) = delete;

    // Đầu vào từ file. Đăng nhập xong mới đọc dữ liệu riêng của tài khoản.
    bool loadUsers(const std::string& baseDataDir);
    static std::string getUserDataDir(const std::string& baseDataDir, const std::string& username);
    bool loadAll(const std::string& userDir);

    // Tài khoản. Đăng ký và đổi mật khẩu trả về kết quả để giao diện báo lỗi.
    bool login(const std::string& username, const std::string& password);
    AccountResult registerUser(const std::string& username, const std::string& password,
                                const std::string& name, const std::string& baseDataDir);
    AccountResult changePassword(const std::string& oldPassword, const std::string& newPassword,
                                 const std::string& baseDataDir);
    void logout();

    const std::string& getCurrentUsername() const;

    // Xử lý ví. Chỉ xóa được ví chưa có giao dịch.
    bool addWallet(const std::string& name, WalletType type, long long initialBalance);
    bool updateWallet(int id, const std::string& name, WalletType type);
    bool deleteWallet(int id);

    // Kiểm tra số dư trước khi lưu. Các hàm này không thay đổi ví.
    long long availableBalance(const Wallet& wallet, int editingId) const;
    BalanceValidationResult validateTransaction(const TransactionInput& input) const;
    BalanceValidationResult validateUpdateTransaction(int id, long long newAmount, const Date& newDate,
                                                       int newWalletId) const;
    BalanceValidationResult validateDeleteTransaction(int id) const;

    // Đầu vào gồm loại, số tiền, ngày, ví, danh mục và ghi chú.
    // Trả về true khi đã thêm hoặc sửa giao dịch và cập nhật số dư.
    bool applyTransaction(const TransactionInput& input);
    bool addTransaction(Transaction* tx, const std::string& categoryName, CategoryType categoryType);
    bool updateTransaction(int id, long long newAmount, const Date& newDate,
                           const std::string& newNote, int newWalletId,
                           const std::string& newCategoryName, CategoryType newCatType);
    bool deleteTransaction(int id);

    // Đầu ra cho bảng giao dịch. Lọc theo điều kiện, ngày mới nhất ở trên.
    bool getFilteredTransactions(LinkedList<Transaction*>& result,
                                 const Date& from = Date(0, 0, 0), const Date& to = Date(0, 0, 0),
                                 int walletId = 0, int categoryId = 0, int type = 0) const;

    // Đầu vào là tháng và năm. Kết quả dùng cho lịch, thẻ tổng và biểu đồ.
    TransactionTotals getMonthlyTotals(int month, int year) const;
    void get6MonthsStats(int endMonth, int endYear, MonthStat outStats[6]) const;
    void getExpenseByCategory(int month, int year, LinkedList<CategoryExpense>& outList) const;
    DailyExpenseList getExpenseByDay(int month, int year) const;

    // Dữ liệu chỉ đọc để hiển thị trên giao diện.
    const BudgetPlan& getPlan() const { return currentPlan; }
    const WalletManager& getWalletManager() const;
    const CategoryManager& getCategoryManager() const;
    const TransactionManager& getTransactionManager() const;

    // users.dat lưu tài khoản. account.dat lưu kế hoạch, ví, danh mục và giao dịch.
    bool saveUsers(const std::string& baseDataDir) const;
    bool saveAll(const std::string& userDir) const;
    bool savePlan(const std::string& userDir, const BudgetPlan& plan);
};
