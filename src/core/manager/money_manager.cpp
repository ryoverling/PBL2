#include "money_manager.h"
#include "file_storage.h"
#include <filesystem>

void MoneyManager::clearAll() {
    walletManager.clear();
    categoryManager.clear();
    transactionManager.clear();
}

bool MoneyManager::loadUsers(const std::string& baseDataDir) {
    return userManager.loadUsers(baseDataDir + "/users.dat");
}

bool MoneyManager::saveUsers(const std::string& baseDataDir) const {
    return userManager.saveUsers(baseDataDir + "/users.dat");
}

bool MoneyManager::login(const std::string& username, const std::string& password) {
    bool ok = userManager.login(username, password);
    if (ok) {
        currentUsername = CategoryManager::normalizeName(username);
    }
    return ok;
}

RegisterResult MoneyManager::registerUser(const std::string& username, const std::string& password,
                                          const std::string& name, const std::string& baseDataDir) {
    return userManager.registerUser(username, password, name, baseDataDir + "/users.dat");
}

bool MoneyManager::changePassword(const std::string& username, const std::string& oldPassword, const std::string& newPassword) {
    return userManager.changePassword(username, oldPassword, newPassword);
}

void MoneyManager::logout() {
    currentUsername.clear();
    clearAll();
}

const std::string& MoneyManager::getCurrentUsername() const {
    return currentUsername;
}

std::string MoneyManager::getUserDataDir(const std::string& baseDataDir, const std::string& username) {
    return baseDataDir + "/" + CategoryManager::normalizeName(username);
}

bool MoneyManager::loadAll(const std::string& userDir) {
    clearAll();
    const std::string wallets = userDir + "/wallets.dat";
    const std::string categories = userDir + "/categories.dat";
    const std::string transactions = userDir + "/transactions.dat";

    // Tài khoản mới có thể chưa tạo ví, hoặc chỉ có kế hoạch.
    std::error_code error;
    std::filesystem::create_directories(userDir, error);
    if (error) return false;
    bool hasData = false;
    for (const auto& file : {wallets, categories, transactions}) {
        if (std::filesystem::exists(file, error)) hasData = true;
        if (error) return false;
    }
    if (!hasData) return true;

    // Ba file được lưu cùng nhau. Dừng nếu dữ liệu thiếu hoặc không đọc được.
    bool loaded = FileStorage::loadWallets(wallets, walletManager.getWallets())
               && FileStorage::loadCategories(categories, categoryManager.getCategories())
               && FileStorage::loadTransactions(transactions, transactionManager.getTransactions());
    if (!loaded) clearAll();
    return loaded;
}

bool MoneyManager::saveAll(const std::string& userDir) const {
    bool w = FileStorage::saveWallets(userDir + "/wallets.dat", walletManager.getWallets());
    bool c = FileStorage::saveCategories(userDir + "/categories.dat", categoryManager.getCategories());
    bool t = FileStorage::saveTransactions(userDir + "/transactions.dat", transactionManager.getTransactions());
    return w && c && t;
}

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

const WalletManager& MoneyManager::getWalletManager() const { return walletManager; }

const CategoryManager& MoneyManager::getCategoryManager() const { return categoryManager; }

const TransactionManager& MoneyManager::getTransactionManager() const { return transactionManager; }

bool MoneyManager::addTransaction(Transaction* tx, const std::string& categoryName, CategoryType categoryType) {
    if (!tx || tx->getAmount() <= 0 || !tx->getDate().isValid()) return false;
    Wallet* wallet = walletManager.findById(tx->getWalletId());
    if (!wallet || CategoryManager::normalizeName(categoryName).empty()) return false;
    CategoryType expectedType = tx->getType() == TransactionType::INCOME
                              ? CategoryType::INCOME : CategoryType::EXPENSE;
    if (categoryType != expectedType) return false;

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

BalanceValidationResult MoneyManager::validateAddTransaction(const Transaction& tx) const {
    return transactionManager.validateAdd(&tx, walletManager.findById(tx.getWalletId()));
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
