#include "file_storage.h"
#include "model/transaction.h"
#include <fstream>
#include <filesystem>
#include <mutex>
#include <sstream>

namespace {

std::mutex g_fileStorageMutex;

// Giải phóng các giao dịch cũ trước khi nạp lại danh sách.
void clearOwnedTransactions(LinkedList<Transaction*>& transactions) {
    for (Node<Transaction*>* cur = transactions.getHead(); cur != nullptr; cur = cur->next) {
        delete cur->data;
    }
    transactions.clear();
}

struct RecordFields {
    static constexpr int MaxFields = 7;
    std::string values[MaxFields];
    int count = 0;

    const std::string& operator[](int index) const { return values[index]; }
};

// Giữ cả các trường trống, ví dụ khi người dùng bỏ qua ghi chú.
RecordFields tachTruong(const std::string& line) {
    RecordFields result;
    size_t start = 0;
    while (result.count < RecordFields::MaxFields) {
        size_t end = line.find('|', start);
        result.values[result.count++] = line.substr(start, end - start);
        if (end == std::string::npos) break;
        start = end + 1;
    }
    return result;
}

Transaction* parseTransaction(const RecordFields& fields) {
    int type = std::stoi(fields[0]);
    int id = std::stoi(fields[1]);
    long long amount = std::stoll(fields[2]);
    Date date = Date::fromString(fields[3]);
    if (!date.isValid()) return nullptr;
    std::string note = fields[4];
    int walletId = std::stoi(fields[5]);
    int categoryId = std::stoi(fields[6]);
    if (type == 1) return new Income(id, amount, date, note, walletId, categoryId);
    if (type == 2) return new Expense(id, amount, date, note, walletId, categoryId);
    return nullptr;
}

// Chuẩn bị dữ liệu trước khi ghi ra file.
std::string safeTransactionNote(const std::string& note) {
    std::string safeNote = note;
    for (char& c : safeNote) if (c == '|') c = '/';
    return safeNote;
}

// Chỉ thay file cũ sau khi đã ghi xong file tạm.
bool commitAtomicFile(const std::string& targetPath, const std::string& content) {
    std::error_code error;
    auto parent = std::filesystem::path(targetPath).parent_path();
    if (!parent.empty()) std::filesystem::create_directories(parent, error);
    if (error) return false;
    const std::string tmpPath = targetPath + ".tmp";
    {
        std::ofstream file(tmpPath, std::ios::binary);
        if (!file.is_open()) return false;
        file.write(content.data(), content.size());
        file.close();
        if (!file.good()) return false;
    }
    std::filesystem::rename(tmpPath, targetPath, error);
    return !error;
}

} // anonymous namespace

// Đầu vào từ file. Bỏ qua dòng trống và dòng chú thích bắt đầu bằng #.
bool FileStorage::loadUsers(const std::string& path, LinkedList<User>& users) {
    std::lock_guard<std::mutex> lock(g_fileStorageMutex);
    std::ifstream file(path);
    if (!file.is_open()) return false;
    users.clear();
    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') continue;
        RecordFields fields = tachTruong(line);
        if (fields.count < 3) return false;
        users.pushBack(User(fields[0], fields[1], fields[2]));
    }
    return !file.bad();
}

bool FileStorage::loadWallets(const std::string& path, LinkedList<Wallet>& wallets) {
    std::lock_guard<std::mutex> lock(g_fileStorageMutex);
    std::ifstream file(path);
    if (!file.is_open()) return false;
    wallets.clear();
    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') continue;
        RecordFields fields = tachTruong(line);
        if (fields.count < 4) return false;
        try {
            int id = std::stoi(fields[0]);
            std::string name = fields[1];
            WalletType type = walletTypeFromInt(std::stoi(fields[2]));
            long long balance = std::stoll(fields[3]);
            wallets.pushBack(Wallet(id, name, type, balance));
        } catch (...) { return false; }
    }
    return !file.bad();
}

bool FileStorage::loadCategories(const std::string& path, LinkedList<Category>& categories) {
    std::lock_guard<std::mutex> lock(g_fileStorageMutex);
    std::ifstream file(path);
    if (!file.is_open()) return false;
    categories.clear();
    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') continue;
        RecordFields fields = tachTruong(line);
        if (fields.count < 3) return false;
        try {
            int id = std::stoi(fields[0]);
            std::string name = fields[1];
            CategoryType type = categoryTypeFromInt(std::stoi(fields[2]));
            categories.pushBack(Category(id, name, type));
        } catch (...) { return false; }
    }
    return !file.bad();
}

bool FileStorage::loadTransactions(const std::string& path, LinkedList<Transaction*>& transactions) {
    std::lock_guard<std::mutex> lock(g_fileStorageMutex);
    std::ifstream file(path);
    if (!file.is_open()) return false;
    clearOwnedTransactions(transactions);
    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') continue;
        RecordFields fields = tachTruong(line);
        if (fields.count < 7) return false;
        try {
            Transaction* tx = parseTransaction(fields);
            if (!tx) return false;
            transactions.pushBack(tx);
        } catch (...) { return false; }
    }
    return !file.bad();
}

bool FileStorage::loadPlan(const std::string& userDir, BudgetPlan& plan) {
    plan = BudgetPlan();
    if (userDir.empty()) return false;
    std::lock_guard<std::mutex> lock(g_fileStorageMutex);
    std::ifstream file(userDir + "/plan.dat");
    if (!file.is_open()) return false;

    std::string line;
    while (std::getline(file, line)) {
        if (line.empty()) continue;
        std::stringstream ss(line);
        std::string type;
        if (!std::getline(ss, type, '|')) continue;

        if (type == "budget") {
            std::string amountStr;
            if (std::getline(ss, amountStr)) {
                try { plan.monthlyBudget = std::stoll(amountStr); } catch (...) {}
            }
        } else if (type == "goal") {
            std::string curStr, tarStr;
            std::getline(ss, plan.goalName, '|');
            std::getline(ss, curStr, '|');
            std::getline(ss, tarStr, '|');
            std::getline(ss, plan.targetDate);
            try { plan.currentSaved = std::stoll(curStr); } catch (...) {}
            try { plan.targetAmount = std::stoll(tarStr); } catch (...) {}
        }
    }
    return true;
}

// Đầu ra theo đúng thứ tự các trường mà nhóm hàm đọc ở trên sử dụng.
bool FileStorage::saveUsers(const std::string& path, const LinkedList<User>& users) {
    std::lock_guard<std::mutex> lock(g_fileStorageMutex);
    std::ostringstream ss;
    for (const Node<User>* cur = users.getHead(); cur != nullptr; cur = cur->next) {
        ss << cur->data.getUsername() << "|" << cur->data.getPassword() << "|" << cur->data.getName() << "\n";
    }
    return commitAtomicFile(path, ss.str());
}

bool FileStorage::saveWallets(const std::string& path, const LinkedList<Wallet>& wallets) {
    std::lock_guard<std::mutex> lock(g_fileStorageMutex);
    std::ostringstream ss;
    for (Node<Wallet>* cur = wallets.getHead(); cur != nullptr; cur = cur->next) {
        const Wallet& w = cur->data;
        ss << w.getId() << "|" << w.getName() << "|"
           << static_cast<int>(w.getType()) << "|" << w.getBalance() << "\n";
    }
    return commitAtomicFile(path, ss.str());
}

bool FileStorage::saveCategories(const std::string& path, const LinkedList<Category>& categories) {
    std::lock_guard<std::mutex> lock(g_fileStorageMutex);
    std::ostringstream ss;
    for (Node<Category>* cur = categories.getHead(); cur != nullptr; cur = cur->next) {
        const Category& c = cur->data;
        ss << c.getId() << "|" << c.getName() << "|"
           << static_cast<int>(c.getType()) << "\n";
    }
    return commitAtomicFile(path, ss.str());
}

bool FileStorage::saveTransactions(const std::string& path, const LinkedList<Transaction*>& transactions) {
    std::lock_guard<std::mutex> lock(g_fileStorageMutex);
    std::ostringstream ss;
    for (Node<Transaction*>* cur = transactions.getHead(); cur != nullptr; cur = cur->next) {
        Transaction* tx = cur->data;
        if (!tx) continue;
        int typeVal = (tx->getType() == TransactionType::INCOME) ? 1 : 2;
        std::string safeNote = safeTransactionNote(tx->getNote());
        ss << typeVal << "|" << tx->getId() << "|"
           << tx->getAmount() << "|"
           << tx->getDate().toFileString() << "|"
           << safeNote << "|"
           << tx->getWalletId() << "|"
           << tx->getCategoryId() << "\n";
    }
    return commitAtomicFile(path, ss.str());
}

bool FileStorage::savePlan(const std::string& userDir, const BudgetPlan& plan) {
    if (userDir.empty()) return false;
    std::lock_guard<std::mutex> lock(g_fileStorageMutex);
    std::ostringstream data;
    data << "budget|" << plan.monthlyBudget << "\n";
    data << "goal|" << plan.goalName << "|" << plan.currentSaved << "|"
         << plan.targetAmount << "|" << plan.targetDate << "\n";
    return commitAtomicFile(userDir + "/plan.dat", data.str());
}
