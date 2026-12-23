#include "file_storage.h"
#include "model/transaction.h"
#include <chrono>
#include <fstream>
#include <filesystem>
#include <sstream>

// Giải phóng các giao dịch cũ trước khi nạp lại danh sách.
static void clearOwnedTransactions(LinkedList<Transaction*>& transactions) {
    for (Node<Transaction*>* cur = transactions.getHead(); cur != nullptr; cur = cur->next) {
        delete cur->data;
    }
    transactions.clear();
}

struct RecordFields {
    static const int MaxFields = 7;
    std::string values[MaxFields];
    int count = 0;

    const std::string& operator[](int index) const { return values[index]; }
};

// Giữ cả các trường trống, ví dụ khi người dùng bỏ qua ghi chú.
static RecordFields tachTruong(const std::string& line) {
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

static Transaction* parseTransaction(const RecordFields& fields) {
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
static std::string safeTransactionNote(const std::string& note) {
    std::string safeNote = note;
    for (char& c : safeNote) {
        if (c == '|') c = '/';
        if (c == '\n' || c == '\r') c = ' ';
    }
    return safeNote;
}

// Ghi ra tệp tạm trước rồi mới đổi tên thay thế tệp cũ để tránh hỏng dữ liệu.
static bool saveFileSafe(const std::string& targetPath, const std::string& content) {
    std::error_code error;
    std::filesystem::path parent = std::filesystem::path(targetPath).parent_path();
    if (!parent.empty()) std::filesystem::create_directories(parent, error);
    if (error) return false;
    // Tạo thư mục tạm riêng cho từng lần lưu để các cửa sổ không dùng chung tệp tạm.
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    std::string tempDir;
    for (int attempt = 0; ; ++attempt) {
        tempDir = targetPath + ".tmp-" + std::to_string(stamp) + "-" + std::to_string(attempt);
        if (std::filesystem::create_directory(tempDir, error)) break;
        if (error) return false;
    }

    const std::string tmpPath = tempDir + "/pending";
    std::ofstream file(tmpPath, std::ios::binary);
    bool saved = false;
    if (file.is_open()) {
        file.write(content.data(), content.size());
        file.close();
        if (file.good()) {
            std::filesystem::rename(tmpPath, targetPath, error);
            saved = !error;
        }
    }
    if (!saved) std::filesystem::remove(tmpPath, error);
    std::filesystem::remove(tempDir, error);
    return saved;
}

// Đầu vào từ file. Bỏ qua dòng trống và dòng chú thích bắt đầu bằng #.
bool FileStorage::loadUsers(const std::string& path, LinkedList<User>& users) {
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

static bool readWallet(const std::string& line, LinkedList<Wallet>& wallets) {
    const RecordFields fields = tachTruong(line);
    if (fields.count < 4) return false;
    try {
        const int id = std::stoi(fields[0]);
        const WalletType type = walletTypeFromInt(std::stoi(fields[2]));
        const long long balance = std::stoll(fields[3]);
        wallets.pushBack(Wallet(id, fields[1], type, balance));
    } catch (...) { return false; }
    return true;
}

static bool readCategory(const std::string& line, LinkedList<Category>& categories) {
    const RecordFields fields = tachTruong(line);
    if (fields.count < 3) return false;
    try {
        const int id = std::stoi(fields[0]);
        const CategoryType type = categoryTypeFromInt(std::stoi(fields[2]));
        categories.pushBack(Category(id, fields[1], type));
    } catch (...) { return false; }
    return true;
}

static bool readTransaction(const std::string& line, LinkedList<Transaction*>& transactions) {
    const RecordFields fields = tachTruong(line);
    if (fields.count < 7) return false;
    Transaction* tx = nullptr;
    try {
        tx = parseTransaction(fields);
        if (!tx) return false;
        transactions.pushBack(tx);
    } catch (...) {
        delete tx;
        return false;
    }
    return true;
}

bool FileStorage::loadWallets(const std::string& path, LinkedList<Wallet>& wallets) {
    std::ifstream file(path);
    if (!file.is_open()) return false;
    wallets.clear();
    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') continue;
        if (!readWallet(line, wallets)) return false;
    }
    return !file.bad();
}

bool FileStorage::loadCategories(const std::string& path, LinkedList<Category>& categories) {
    std::ifstream file(path);
    if (!file.is_open()) return false;
    categories.clear();
    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') continue;
        if (!readCategory(line, categories)) return false;
    }
    return !file.bad();
}

bool FileStorage::loadTransactions(const std::string& path, LinkedList<Transaction*>& transactions) {
    std::ifstream file(path);
    if (!file.is_open()) return false;
    clearOwnedTransactions(transactions);
    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') continue;
        if (!readTransaction(line, transactions)) return false;
    }
    return !file.bad();
}

bool FileStorage::loadAccount(const std::string& userDir, LinkedList<Wallet>& wallets,
                             LinkedList<Category>& categories, LinkedList<Transaction*>& transactions) {
    std::ifstream file(userDir + "/account.dat");
    std::string line;
    if (!std::getline(file, line) || line != "MoneyManager|1") return false;

    while (std::getline(file, line)) {
        if (line == "end") return file.peek() == std::char_traits<char>::eof() && !file.bad();
        const size_t separator = line.find('|');
        if (separator == std::string::npos) return false;
        const std::string kind = line.substr(0, separator);
        const std::string record = line.substr(separator + 1);

        if (kind == "wallet") {
            if (!readWallet(record, wallets)) return false;
        } else if (kind == "category") {
            if (!readCategory(record, categories)) return false;
        } else if (kind == "transaction") {
            if (!readTransaction(record, transactions)) return false;
        } else {
            return false;
        }
    }
    return false;
}

bool FileStorage::loadPlan(const std::string& userDir, BudgetPlan& plan) {
    plan = BudgetPlan();
    if (userDir.empty()) return false;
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
    std::ostringstream ss;
    for (const Node<User>* cur = users.getHead(); cur != nullptr; cur = cur->next) {
        ss << cur->data.getUsername() << "|" << cur->data.getPassword() << "|" << cur->data.getName() << "\n";
    }
    return saveFileSafe(path, ss.str());
}

bool FileStorage::saveAccount(const std::string& userDir, const LinkedList<Wallet>& wallets,
                             const LinkedList<Category>& categories, const LinkedList<Transaction*>& transactions) {
    if (userDir.empty()) return false;
    std::ostringstream ss;
    ss << "MoneyManager|1\n";
    for (Node<Wallet>* cur = wallets.getHead(); cur != nullptr; cur = cur->next) {
        const Wallet& w = cur->data;
        if (w.getName().find_first_of("|\r\n") != std::string::npos) return false;
        ss << "wallet|" << w.getId() << "|" << w.getName() << "|"
           << static_cast<int>(w.getType()) << "|" << w.getBalance() << "\n";
    }
    for (Node<Category>* cur = categories.getHead(); cur != nullptr; cur = cur->next) {
        const Category& c = cur->data;
        if (c.getName().find_first_of("|\r\n") != std::string::npos) return false;
        ss << "category|" << c.getId() << "|" << c.getName() << "|"
           << static_cast<int>(c.getType()) << "\n";
    }
    for (Node<Transaction*>* cur = transactions.getHead(); cur != nullptr; cur = cur->next) {
        Transaction* tx = cur->data;
        if (!tx) continue;
        int typeVal = (tx->getType() == TransactionType::INCOME) ? 1 : 2;
        std::string safeNote = safeTransactionNote(tx->getNote());
        ss << "transaction|" << typeVal << "|" << tx->getId() << "|"
           << tx->getAmount() << "|"
           << tx->getDate().toFileString() << "|"
           << safeNote << "|"
           << tx->getWalletId() << "|"
           << tx->getCategoryId() << "\n";
    }
    ss << "end\n";
    return ss.good() && saveFileSafe(userDir + "/account.dat", ss.str());
}

bool FileStorage::savePlan(const std::string& userDir, const BudgetPlan& plan) {
    if (userDir.empty()) return false;
    if (plan.goalName.find_first_of("|\r\n") != std::string::npos) return false;
    std::ostringstream data;
    data << "budget|" << plan.monthlyBudget << "\n";
    data << "goal|" << plan.goalName << "|" << plan.currentSaved << "|"
         << plan.targetAmount << "|" << plan.targetDate << "\n";
    return saveFileSafe(userDir + "/plan.dat", data.str());
}
