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
    // Đọc hai tệp dữ liệu hiện tại. Trả về false nếu tệp không hợp lệ.
    static bool loadUsers(const std::string& path, LinkedList<User>& users);
    static bool loadAccount(const std::string& userDir, LinkedList<Wallet>& wallets,
                            LinkedList<Category>& categories, LinkedList<Transaction*>& transactions,
                            BudgetPlan& plan);

    // Đầu ra là các file .dat. Trả về true khi ghi xong và thay được file cũ.
    static bool saveUsers(const std::string& path, const LinkedList<User>& users);
    static bool saveAccount(const std::string& userDir, const LinkedList<Wallet>& wallets,
                            const LinkedList<Category>& categories, const LinkedList<Transaction*>& transactions,
                            const BudgetPlan& plan);
};
