#include "money_manager.h"
#include "file_storage.h"
#include <filesystem>

// Xóa dữ liệu trong bộ nhớ trước khi chuyển tài khoản.
void MoneyManager::clearAll() {
    walletManager.clear();
    categoryManager.clear();
    transactionManager.clear();
    currentPlan = BudgetPlan();
}

// Đọc tài khoản và dữ liệu cá nhân từ file.
bool MoneyManager::loadUsers(const std::string& baseDataDir) {
    return userManager.loadUsers(baseDataDir + "/users.dat");
}

std::string MoneyManager::getUserDataDir(const std::string& baseDataDir, const std::string& username) {
    return baseDataDir + "/" + CategoryManager::normalizeName(username);
}

bool MoneyManager::loadAll(const std::string& userDir) {
    clearAll();
    if (userDir.empty()) return false;
    const std::string wallets = userDir + "/wallets.dat";
    const std::string categories = userDir + "/categories.dat";
    const std::string transactions = userDir + "/transactions.dat";

    // Tài khoản mới có thể chưa tạo ví, hoặc chỉ có kế hoạch.
    std::error_code error;
    std::filesystem::create_directories(userDir, error);
    if (error) return false;

    const bool hasAccount = std::filesystem::exists(userDir + "/account.dat", error);
    if (error) return false;
    if (hasAccount) {
        const bool loaded = FileStorage::loadAccount(userDir, walletManager.getWallets(),
                 categoryManager.getCategories(), transactionManager.getTransactions(), currentPlan);
        if (!loaded) clearAll();
        return loaded;
    }

    // Chưa có account.dat thì đọc kế hoạch và bộ ba tệp của phiên bản cũ.
    FileStorage::loadPlan(userDir, currentPlan);

    bool hasData = false;
    for (const auto& file : {wallets, categories, transactions}) {
        if (std::filesystem::exists(file, error)) hasData = true;
        if (error) return false;
    }
    if (!hasData) return true;

    // Đọc bộ ba tệp của bản cũ khi tài khoản chưa có account.dat.
    bool loaded = FileStorage::loadWallets(wallets, walletManager.getWallets())
               && FileStorage::loadCategories(categories, categoryManager.getCategories())
               && FileStorage::loadTransactions(transactions, transactionManager.getTransactions());
    if (!loaded) clearAll();
    return loaded;
}

// Tài khoản.
bool MoneyManager::login(const std::string& username, const std::string& password) {
    bool ok = userManager.login(username, password);
    if (ok) {
        currentUsername = CategoryManager::normalizeName(username);
    }
    return ok;
}

AccountResult MoneyManager::registerUser(const std::string& username, const std::string& password,
                                          const std::string& name, const std::string& baseDataDir) {
    return userManager.registerUser(username, password, name, baseDataDir + "/users.dat");
}

AccountResult MoneyManager::changePassword(const std::string& oldPassword, const std::string& newPassword,
                                           const std::string& baseDataDir) {
    return userManager.changePassword(currentUsername, oldPassword, newPassword, baseDataDir + "/users.dat");
}

void MoneyManager::logout() {
    currentUsername.clear();
    clearAll();
}

const std::string& MoneyManager::getCurrentUsername() const {
    return currentUsername;
}

// Ví tiền.
bool MoneyManager::addWallet(const std::string& name, WalletType type, long long initialBalance) {
    return walletManager.addWallet(name, type, initialBalance);
}

bool MoneyManager::updateWallet(int id, const std::string& name, WalletType type) {
    return walletManager.updateWallet(id, name, type);
}

bool MoneyManager::deleteWallet(int id) {
    bool isUsed = transactionManager.isWalletUsed(id);
    return walletManager.deleteWallet(id, isUsed);
}

// Kiểm tra số dư trước khi người dùng xác nhận giao dịch.
long long MoneyManager::availableBalance(const Wallet& wallet, int editingId) const {
    long long balance = wallet.getBalance();
    if (editingId <= 0) return balance;

    // Khi sửa khoản chi cùng ví, cộng lại số tiền cũ trước khi so sánh.
    const Transaction* oldTx = transactionManager.findById(editingId);
    if (oldTx && oldTx->getWalletId() == wallet.getId() && oldTx->getType() == TransactionType::EXPENSE) {
        balance += oldTx->getAmount();
    }
    return balance;
}

BalanceValidationResult MoneyManager::validateTransaction(const TransactionInput& input) const {
    if (input.id > 0) {
        return validateUpdateTransaction(input.id, input.amount, input.date, input.walletId);
    }

    // Mô phỏng giao dịch mới trước khi tạo danh mục và trừ tiền.
    const int id = transactionManager.getNextId();
    const Wallet* wallet = walletManager.findById(input.walletId);
    if (input.type == TransactionType::INCOME) {
        Income income(id, input.amount, input.date, input.note, input.walletId, 0);
        return transactionManager.validateAdd(&income, wallet);
    }
    Expense expense(id, input.amount, input.date, input.note, input.walletId, 0);
    return transactionManager.validateAdd(&expense, wallet);
}

BalanceValidationResult MoneyManager::validateUpdateTransaction(int id, long long newAmount, const Date& newDate,
                                                                 int newWalletId) const {
    const Transaction* oldTx = transactionManager.findById(id);
    const Wallet* oldWallet = oldTx ? walletManager.findById(oldTx->getWalletId()) : nullptr;
    const Wallet* newWallet = walletManager.findById(newWalletId);
    return transactionManager.validateUpdate(id, newAmount, newDate, newWalletId, oldWallet, newWallet);
}

BalanceValidationResult MoneyManager::validateDeleteTransaction(int id) const {
    const Transaction* tx = transactionManager.findById(id);
    const Wallet* wallet = tx ? walletManager.findById(tx->getWalletId()) : nullptr;
    return transactionManager.validateDelete(id, wallet);
}

// Chỉ cập nhật dữ liệu sau khi người dùng bấm Lưu.
bool MoneyManager::applyTransaction(const TransactionInput& input) {
    const bool isIncome = input.type == TransactionType::INCOME;
    const CategoryType type = isIncome ? CategoryType::INCOME : CategoryType::EXPENSE;
    if (input.id > 0) {
        return updateTransaction(input.id, input.amount, input.date, input.note,
                                 input.walletId, input.categoryName, type);
    }

    const int id = transactionManager.getNextId();
    Transaction* tx;
    if (isIncome) {
        tx = new Income(id, input.amount, input.date, input.note, input.walletId, 0);
    } else {
        tx = new Expense(id, input.amount, input.date, input.note, input.walletId, 0);
    }
    if (addTransaction(tx, input.categoryName, type)) return true;

    // Danh sách chỉ nhận quyền quản lý giao dịch khi thêm thành công.
    delete tx;
    return false;
}

bool MoneyManager::addTransaction(Transaction* tx, const std::string& categoryName, CategoryType categoryType) {
    if (!tx || tx->getAmount() <= 0 || !tx->getDate().isValid()) return false;
    Wallet* wallet = walletManager.findById(tx->getWalletId());
    if (!wallet || CategoryManager::normalizeName(categoryName).empty()) return false;
    CategoryType expectedType = tx->getType() == TransactionType::INCOME
                              ? CategoryType::INCOME : CategoryType::EXPENSE;
    if (categoryType != expectedType) return false;
    if (!transactionManager.validateAdd(tx, wallet).isValid) return false;

    int catId = categoryManager.findOrCreateCategory(categoryName, categoryType);
    if (catId <= 0) return false;
    const Category* category = categoryManager.findById(catId);
    if (!category) return false;

    tx->setCategoryId(catId);
    return transactionManager.addTransaction(tx, wallet, category);
}

bool MoneyManager::updateTransaction(int id, long long newAmount, const Date& newDate,
                                     const std::string& newNote, int newWalletId,
                                     const std::string& newCategoryName, CategoryType newCatType) {
    if (newAmount <= 0 || !newDate.isValid()) return false;
    if (CategoryManager::normalizeName(newCategoryName).empty()) return false;
    Transaction* oldTx = transactionManager.findById(id);
    if (!oldTx) return false;
    CategoryType expectedType = oldTx->getType() == TransactionType::INCOME
                              ? CategoryType::INCOME : CategoryType::EXPENSE;
    if (newCatType != expectedType) return false;
    Wallet* oldWallet = walletManager.findById(oldTx->getWalletId());
    Wallet* newWallet = walletManager.findById(newWalletId);
    if (!oldWallet || !newWallet) return false;
    if (!transactionManager.validateUpdate(id, newAmount, newDate, newWalletId,
                                           oldWallet, newWallet).isValid) return false;
    int newCategoryId = categoryManager.findOrCreateCategory(newCategoryName, newCatType);
    if (newCategoryId <= 0) return false;
    const Category* newCategory = categoryManager.findById(newCategoryId);
    if (!newCategory) return false;
    return transactionManager.updateTransaction(id, newAmount, newDate, newNote,
                                                newWalletId, newCategoryId,
                                                oldWallet, newWallet, newCategory);
}

bool MoneyManager::deleteTransaction(int id) {
    Transaction* tx = transactionManager.findById(id);
    if (!tx) return false;
    Wallet* wallet = walletManager.findById(tx->getWalletId());
    if (!wallet) return false;
    return transactionManager.deleteTransaction(id, wallet);
}

// Lọc và tính số liệu để giao diện hiển thị.
bool MoneyManager::getFilteredTransactions(LinkedList<Transaction*>& result,
                                           const Date& from, const Date& to,
                                           int walletId, int categoryId, int type) const {
    if (from.isValid() && to.isValid() && to < from) {
        result.clear();
        return false;
    }
    transactionManager.filterTransactions(result, from, to, walletId, categoryId, type);
    return true;
}

TransactionTotals MoneyManager::getMonthlyTotals(int month, int year) const {
    return StatUtils::getMonthlyTotals(month, year, transactionManager.getTransactions());
}

void MoneyManager::get6MonthsStats(int endMonth, int endYear, MonthStat outStats[6]) const {
    StatUtils::get6MonthsStats(endMonth, endYear, transactionManager.getTransactions(), outStats);
}

void MoneyManager::getExpenseByCategory(int month, int year, LinkedList<CategoryExpense>& outList) const {
    StatUtils::getExpenseByCategory(month, year, transactionManager.getTransactions(), categoryManager.getCategories(), outList);
}

DailyExpenseList MoneyManager::getExpenseByDay(int month, int year) const {
    return StatUtils::getExpenseByDay(transactionManager.getTransactions(), month, year);
}

const WalletManager& MoneyManager::getWalletManager() const { return walletManager; }

const CategoryManager& MoneyManager::getCategoryManager() const { return categoryManager; }

const TransactionManager& MoneyManager::getTransactionManager() const { return transactionManager; }

// Ghi dữ liệu ra file.
bool MoneyManager::saveUsers(const std::string& baseDataDir) const {
    return userManager.saveUsers(baseDataDir + "/users.dat");
}

bool MoneyManager::saveAll(const std::string& userDir) const {
    return FileStorage::saveAccount(userDir, walletManager.getWallets(),
                                    categoryManager.getCategories(), transactionManager.getTransactions(),
                                    currentPlan);
}

bool MoneyManager::savePlan(const std::string& userDir, const BudgetPlan& plan) {
    if (plan.goalName.find_first_of("|\r\n") != std::string::npos ||
        plan.targetDate.find_first_of("|\r\n") != std::string::npos) {
        return false;
    }
    BudgetPlan previousPlan = currentPlan;
    currentPlan = plan;
    if (saveAll(userDir)) {
        std::error_code error;
        std::filesystem::remove(userDir + "/plan.dat", error);
        return true;
    }
    currentPlan = previousPlan;
    return false;
}
