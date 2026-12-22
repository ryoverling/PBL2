#pragma once

#include <string>
#include "linked_list.h"
#include "model/user.h"
#include "model/wallet.h"
#include "model/category.h"
#include "model/transaction.h"
#include "model/budget_plan.h"

// Đọc và ghi dữ liệu văn bản .dat của ứng dụng.
class FileStorage {
public:
    // Đọc / Ghi danh sách toàn bộ tài khoản người dùng (users.dat)
    static bool loadUsers(const std::string& path, LinkedList<User>& users);
    static bool saveUsers(const std::string& path, const LinkedList<User>& users);

    // Đọc / Ghi danh sách Ví tiền
    static bool loadWallets(const std::string& path, LinkedList<Wallet>& wallets);
    static bool saveWallets(const std::string& path, const LinkedList<Wallet>& wallets);

    // Đọc / Ghi danh sách Danh mục
    static bool loadCategories(const std::string& path, LinkedList<Category>& categories);
    static bool saveCategories(const std::string& path, const LinkedList<Category>& categories);

    // Đọc / Ghi danh sách Giao dịch (phân loại Income/Expense bằng if/else)
    static bool loadTransactions(const std::string& path, LinkedList<Transaction*>& transactions);
    static bool saveTransactions(const std::string& path, const LinkedList<Transaction*>& transactions);

    // Đọc / Ghi plan.dat trong thư mục của tài khoản.
    static bool loadPlan(const std::string& userDir, BudgetPlan& plan);
    static bool savePlan(const std::string& userDir, const BudgetPlan& plan);
};
