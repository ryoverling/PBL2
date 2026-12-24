#include "file_storage.h"
#include "model/transaction.h"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <filesystem>
#include <sstream>
#include <vector>

// Giải phóng các giao dịch cũ trước khi nạp lại danh sách.
static void clearOwnedTransactions(LinkedList<Transaction*>& transactions) {
    for (Node<Transaction*>* cur = transactions.getHead(); cur != nullptr; cur = cur->next) {
        delete cur->data;
    }
    transactions.clear();
}

// Cắt khoảng trắng căn cột ở hai đầu trường dữ liệu khi đọc bảng .dat.
static std::string trimField(const std::string& str) {
    size_t first = 0;
    while (first < str.size() && (str[first] == ' ' || str[first] == '\t' || str[first] == '\r')) {
        ++first;
    }
    size_t last = str.size();
    while (last > first && (str[last - 1] == ' ' || str[last - 1] == '\t' || str[last - 1] == '\r')) {
        --last;
    }
    return str.substr(first, last - first);
}

// Đếm số ký tự hiển thị UTF-8 để căn cột thẳng hàng cho tiếng Việt có dấu.
static size_t utf8CharCount(const std::string& str) {
    size_t count = 0;
    for (unsigned char c : str) {
        if ((c & 0xC0) != 0x80) ++count;
    }
    return count;
}

static std::string padRight(const std::string& str, size_t width) {
    size_t len = utf8CharCount(str);
    if (len >= width) return str;
    return str + std::string(width - len, ' ');
}

struct RecordFields {
    static const int MaxFields = 8;
    std::string values[MaxFields];
    int count = 0;

    const std::string& operator[](int index) const { return values[index]; }
};

// Tách các cột theo dấu | và cắt khoảng trắng căn lề hai bên.
static RecordFields tachTruong(const std::string& line) {
    RecordFields result;
    size_t start = 0;
    while (result.count < RecordFields::MaxFields) {
        size_t end = line.find('|', start);
        if (end == std::string::npos) {
            result.values[result.count++] = trimField(line.substr(start));
            break;
        }
        result.values[result.count++] = trimField(line.substr(start, end - start));
        start = end + 1;
    }
    return result;
}

// Định dạng bảng mới: LOAI | ID | SO_TIEN | NGAY | VI | DANH_MUC | GHI_CHU
static Transaction* parseTransactionTable(const RecordFields& fields) {
    int type = std::stoi(fields[0]);
    int id = std::stoi(fields[1]);
    long long amount = std::stoll(fields[2]);
    Date date = Date::fromString(fields[3]);
    if (!date.isValid()) return nullptr;
    int walletId = std::stoi(fields[4]);
    int categoryId = std::stoi(fields[5]);
    std::string note = fields[6];
    if (type == 1) return new Income(id, amount, date, note, walletId, categoryId);
    if (type == 2) return new Expense(id, amount, date, note, walletId, categoryId);
    return nullptr;
}

// Tương thích bản cũ: LOAI | ID | SO_TIEN | NGAY | GHI_CHU | VI | DANH_MUC
static Transaction* parseTransactionLegacy(const RecordFields& fields) {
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

// Chuẩn bị ghi chú trước khi ghi ra file để không làm vỡ cột.
static std::string safeTransactionNote(const std::string& note) {
    std::string safeNote = trimField(note);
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

// Kiểm tra sau dòng [END] chỉ còn dòng trống hoặc chú thích.
static bool hasOnlyTrailingBlankOrComments(std::ifstream& file) {
    std::string rest;
    while (std::getline(file, rest)) {
        std::string trimmed = trimField(rest);
        if (!trimmed.empty() && trimmed[0] != '#') return false;
    }
    return !file.bad();
}

// Đầu vào danh sách tài khoản (hỗ trợ cả bảng [USERS] mới và định dạng cũ).
bool FileStorage::loadUsers(const std::string& path, LinkedList<User>& users) {
    std::ifstream file(path);
    if (!file.is_open()) return false;
    users.clear();

    bool expectEndMarker = false;
    std::string rawLine;
    while (std::getline(file, rawLine)) {
        std::string line = trimField(rawLine);
        if (line.empty() || line[0] == '#') continue;
        if (line == "[USERS]") {
            expectEndMarker = true;
            continue;
        }
        if (line == "[END]") {
            return hasOnlyTrailingBlankOrComments(file);
        }
        RecordFields fields = tachTruong(line);
        if (fields.count < 3 || fields[0].empty() || fields[1].empty()) {
            users.clear();
            return false;
        }
        users.pushBack(User(fields[0], fields[1], fields[2]));
    }
    if (expectEndMarker) {
        users.clear();
        return false;
    }
    return !file.bad();
}

static bool readWallet(const std::string& line, LinkedList<Wallet>& wallets) {
    const RecordFields fields = tachTruong(line);
    if (fields.count < 4 || fields[1].empty()) return false;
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
    if (fields.count < 3 || fields[1].empty()) return false;
    try {
        const int id = std::stoi(fields[0]);
        const CategoryType type = categoryTypeFromInt(std::stoi(fields[2]));
        categories.pushBack(Category(id, fields[1], type));
    } catch (...) { return false; }
    return true;
}

static bool readTransactionRow(const std::string& line, LinkedList<Transaction*>& transactions, bool isTableFormat) {
    const RecordFields fields = tachTruong(line);
    if (fields.count < 7) return false;
    Transaction* tx = nullptr;
    try {
        tx = isTableFormat ? parseTransactionTable(fields) : parseTransactionLegacy(fields);
        if (!tx) return false;
        transactions.pushBack(tx);
    } catch (...) {
        delete tx;
        return false;
    }
    return true;
}

static bool readPlanRow(const std::string& line, BudgetPlan& plan) {
    const RecordFields fields = tachTruong(line);
    if (fields.count < 5) return false;
    try {
        plan.monthlyBudget = std::stoll(fields[0]);
        plan.goalName = fields[1];
        plan.currentSaved = std::stoll(fields[2]);
        plan.targetAmount = std::stoll(fields[3]);
        plan.targetDate = fields[4];
        if (plan.monthlyBudget < 0 || plan.currentSaved < 0 || plan.targetAmount < 0) return false;
    } catch (...) {
        return false;
    }
    return true;
}

bool FileStorage::loadWallets(const std::string& path, LinkedList<Wallet>& wallets) {
    std::ifstream file(path);
    if (!file.is_open()) return false;
    wallets.clear();
    std::string rawLine;
    while (std::getline(file, rawLine)) {
        std::string line = trimField(rawLine);
        if (line.empty() || line[0] == '#') continue;
        if (!readWallet(line, wallets)) return false;
    }
    return !file.bad();
}

bool FileStorage::loadCategories(const std::string& path, LinkedList<Category>& categories) {
    std::ifstream file(path);
    if (!file.is_open()) return false;
    categories.clear();
    std::string rawLine;
    while (std::getline(file, rawLine)) {
        std::string line = trimField(rawLine);
        if (line.empty() || line[0] == '#') continue;
        if (!readCategory(line, categories)) return false;
    }
    return !file.bad();
}

bool FileStorage::loadTransactions(const std::string& path, LinkedList<Transaction*>& transactions) {
    std::ifstream file(path);
    if (!file.is_open()) return false;
    clearOwnedTransactions(transactions);
    std::string rawLine;
    while (std::getline(file, rawLine)) {
        std::string line = trimField(rawLine);
        if (line.empty() || line[0] == '#') continue;
        if (!readTransactionRow(line, transactions, false)) return false;
    }
    return !file.bad();
}

// Tương thích đọc định dạng account.dat phiên bản 1 (MoneyManager|1).
static bool loadLegacyAccountV1(std::ifstream& file, const std::string& userDir,
                                LinkedList<Wallet>& wallets, LinkedList<Category>& categories,
                                LinkedList<Transaction*>& transactions, BudgetPlan& plan) {
    FileStorage::loadPlan(userDir, plan);
    std::string rawLine;
    while (std::getline(file, rawLine)) {
        std::string line = trimField(rawLine);
        if (line == "end") return hasOnlyTrailingBlankOrComments(file);
        const size_t separator = line.find('|');
        if (separator == std::string::npos) return false;
        const std::string kind = trimField(line.substr(0, separator));
        const std::string record = line.substr(separator + 1);

        if (kind == "wallet") {
            if (!readWallet(record, wallets)) return false;
        } else if (kind == "category") {
            if (!readCategory(record, categories)) return false;
        } else if (kind == "transaction") {
            if (!readTransactionRow(record, transactions, false)) return false;
        } else {
            return false;
        }
    }
    return false;
}

bool FileStorage::loadAccount(const std::string& userDir, LinkedList<Wallet>& wallets,
                              LinkedList<Category>& categories, LinkedList<Transaction*>& transactions,
                              BudgetPlan& plan) {
    wallets.clear();
    categories.clear();
    clearOwnedTransactions(transactions);
    plan = BudgetPlan();

    std::ifstream file(userDir + "/account.dat");
    if (!file.is_open()) return false;

    enum class Section { NONE, PLAN, WALLETS, CATEGORIES, TRANSACTIONS };
    Section section = Section::NONE;

    std::string rawLine;
    while (std::getline(file, rawLine)) {
        std::string line = trimField(rawLine);
        if (line.empty() || line[0] == '#') continue;

        if (section == Section::NONE && line == "MoneyManager|1") {
            return loadLegacyAccountV1(file, userDir, wallets, categories, transactions, plan);
        }
        if (line == "[PLAN]")         { section = Section::PLAN; continue; }
        if (line == "[WALLETS]")      { section = Section::WALLETS; continue; }
        if (line == "[CATEGORIES]")   { section = Section::CATEGORIES; continue; }
        if (line == "[TRANSACTIONS]") { section = Section::TRANSACTIONS; continue; }
        if (line == "[END]")          { return hasOnlyTrailingBlankOrComments(file); }

        bool ok = false;
        switch (section) {
            case Section::PLAN:         ok = readPlanRow(line, plan); break;
            case Section::WALLETS:      ok = readWallet(line, wallets); break;
            case Section::CATEGORIES:   ok = readCategory(line, categories); break;
            case Section::TRANSACTIONS: ok = readTransactionRow(line, transactions, true); break;
            default:                    ok = false; break;
        }
        if (!ok) {
            wallets.clear();
            categories.clear();
            clearOwnedTransactions(transactions);
            plan = BudgetPlan();
            return false;
        }
    }
    wallets.clear();
    categories.clear();
    clearOwnedTransactions(transactions);
    plan = BudgetPlan();
    return false;
}

bool FileStorage::loadPlan(const std::string& userDir, BudgetPlan& plan) {
    plan = BudgetPlan();
    if (userDir.empty()) return false;
    std::ifstream file(userDir + "/plan.dat");
    if (!file.is_open()) return false;

    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::stringstream ss(line);
        std::string type;
        if (!std::getline(ss, type, '|')) continue;

        if (type == "budget") {
            std::string amountStr;
            if (std::getline(ss, amountStr)) {
                try { plan.monthlyBudget = std::stoll(trimField(amountStr)); } catch (...) {}
            }
        } else if (type == "goal") {
            std::string curStr, tarStr;
            std::getline(ss, plan.goalName, '|');
            std::getline(ss, curStr, '|');
            std::getline(ss, tarStr, '|');
            std::getline(ss, plan.targetDate);
            plan.goalName = trimField(plan.goalName);
            plan.targetDate = trimField(plan.targetDate);
            try { plan.currentSaved = std::stoll(trimField(curStr)); } catch (...) {}
            try { plan.targetAmount = std::stoll(trimField(tarStr)); } catch (...) {}
        }
    }
    return true;
}

// Ghi danh sách tài khoản theo dạng bảng căn cột thẳng hàng.
bool FileStorage::saveUsers(const std::string& path, const LinkedList<User>& users) {
    size_t wUser = 20;
    size_t wPass = 16;
    for (const Node<User>* cur = users.getHead(); cur != nullptr; cur = cur->next) {
        const User& u = cur->data;
        if (u.getUsername().find_first_of("|\r\n") != std::string::npos ||
            u.getPassword().find_first_of("|\r\n") != std::string::npos ||
            u.getName().find_first_of("|\r\n") != std::string::npos) {
            return false;
        }
        wUser = std::max(wUser, utf8CharCount(u.getUsername()));
        wPass = std::max(wPass, utf8CharCount(u.getPassword()));
    }

    std::ostringstream ss;
    ss << "# ===================================================================\n";
    ss << "# MoneyManager - Danh sách tài khoản người dùng\n";
    ss << "# ===================================================================\n\n";
    ss << "[USERS]\n";
    ss << "# " << padRight("TAI_KHOAN", wUser) << " | "
       << padRight("MAT_KHAU", wPass) << " | TEN_HIEN_THI\n";

    for (const Node<User>* cur = users.getHead(); cur != nullptr; cur = cur->next) {
        const User& u = cur->data;
        ss << "  " << padRight(u.getUsername(), wUser) << " | "
           << padRight(u.getPassword(), wPass) << " | "
           << trimField(u.getName()) << "\n";
    }
    ss << "\n[END]\n";
    return ss.good() && saveFileSafe(path, ss.str());
}

// Ghi trọn bộ Kế hoạch, Ví, Danh mục và Giao dịch (mới nhất ở trên) vào 1 bảng hệ thống.
bool FileStorage::saveAccount(const std::string& userDir, const LinkedList<Wallet>& wallets,
                              const LinkedList<Category>& categories, const LinkedList<Transaction*>& transactions,
                              const BudgetPlan& plan) {
    if (userDir.empty()) return false;
    if (plan.goalName.find_first_of("|\r\n") != std::string::npos ||
        plan.targetDate.find_first_of("|\r\n") != std::string::npos) {
        return false;
    }

    // 1. Tính độ rộng cột cho [PLAN]
    const std::string budgetStr = std::to_string(plan.monthlyBudget);
    const std::string goalName = trimField(plan.goalName);
    const std::string savedStr = std::to_string(plan.currentSaved);
    const std::string targetStr = std::to_string(plan.targetAmount);
    const std::string targetDate = trimField(plan.targetDate);

    const size_t wBudget = std::max<size_t>(14, budgetStr.size());
    const size_t wGoal   = std::max<size_t>(22, utf8CharCount(goalName));
    const size_t wSaved  = std::max<size_t>(14, savedStr.size());
    const size_t wTarget = std::max<size_t>(14, targetStr.size());

    // 2. Tính độ rộng cột cho [WALLETS]
    size_t wWalId = 4;
    size_t wWalName = 24;
    for (const Node<Wallet>* cur = wallets.getHead(); cur != nullptr; cur = cur->next) {
        const Wallet& w = cur->data;
        if (w.getName().find_first_of("|\r\n") != std::string::npos) return false;
        wWalId = std::max(wWalId, std::to_string(w.getId()).size());
        wWalName = std::max(wWalName, utf8CharCount(trimField(w.getName())));
    }

    // 3. Tính độ rộng cột cho [CATEGORIES]
    size_t wCatId = 4;
    size_t wCatName = 28;
    for (const Node<Category>* cur = categories.getHead(); cur != nullptr; cur = cur->next) {
        const Category& c = cur->data;
        if (c.getName().find_first_of("|\r\n") != std::string::npos) return false;
        wCatId = std::max(wCatId, std::to_string(c.getId()).size());
        wCatName = std::max(wCatName, utf8CharCount(trimField(c.getName())));
    }

    // 4. Sắp xếp giao dịch mới nhất lên đầu để mở file thấy ngay giao dịch vừa thao tác
    std::vector<const Transaction*> sortedTx;
    size_t wTxId = 4;
    size_t wTxAmt = 14;
    size_t wTxWal = 4;
    size_t wTxCat = 8;
    for (const Node<Transaction*>* cur = transactions.getHead(); cur != nullptr; cur = cur->next) {
        const Transaction* tx = cur->data;
        if (!tx) continue;
        sortedTx.push_back(tx);
        wTxId  = std::max(wTxId, std::to_string(tx->getId()).size());
        wTxAmt = std::max(wTxAmt, std::to_string(tx->getAmount()).size());
        wTxWal = std::max(wTxWal, std::to_string(tx->getWalletId()).size());
        wTxCat = std::max(wTxCat, std::to_string(tx->getCategoryId()).size());
    }
    std::sort(sortedTx.begin(), sortedTx.end(), [](const Transaction* a, const Transaction* b) {
        if (a->getDate() != b->getDate()) return b->getDate() < a->getDate();
        return a->getId() > b->getId();
    });

    std::ostringstream ss;
    ss << "# =========================================================================\n";
    ss << "# MoneyManager - Hồ sơ dữ liệu tài khoản\n";
    ss << "# LOAI ví: 1=Tiền mặt, 2=Ngân hàng, 3=Ví điện tử | LOAI thu/chi: 1=Thu, 2=Chi\n";
    ss << "# =========================================================================\n\n";

    ss << "[PLAN]\n";
    ss << "# " << padRight("NGAN_SACH", wBudget) << " | "
       << padRight("TEN_MUC_TIEU", wGoal) << " | "
       << padRight("DA_TIET_KIEM", wSaved) << " | "
       << padRight("MUC_TIEU", wTarget) << " | HAN\n";
    ss << "  " << padRight(budgetStr, wBudget) << " | "
       << padRight(goalName, wGoal) << " | "
       << padRight(savedStr, wSaved) << " | "
       << padRight(targetStr, wTarget) << " | "
       << targetDate << "\n\n";

    ss << "[WALLETS]\n";
    ss << "# " << padRight("ID", wWalId) << " | "
       << padRight("TEN_VI", wWalName) << " | "
       << padRight("LOAI", 4) << " | SO_DU\n";
    for (const Node<Wallet>* cur = wallets.getHead(); cur != nullptr; cur = cur->next) {
        const Wallet& w = cur->data;
        ss << "  " << padRight(std::to_string(w.getId()), wWalId) << " | "
           << padRight(trimField(w.getName()), wWalName) << " | "
           << padRight(std::to_string(static_cast<int>(w.getType())), 4) << " | "
           << w.getBalance() << "\n";
    }
    ss << "\n";

    ss << "[CATEGORIES]\n";
    ss << "# " << padRight("ID", wCatId) << " | "
       << padRight("TEN_DANH_MUC", wCatName) << " | LOAI\n";
    for (const Node<Category>* cur = categories.getHead(); cur != nullptr; cur = cur->next) {
        const Category& c = cur->data;
        ss << "  " << padRight(std::to_string(c.getId()), wCatId) << " | "
           << padRight(trimField(c.getName()), wCatName) << " | "
           << static_cast<int>(c.getType()) << "\n";
    }
    ss << "\n";

    ss << "[TRANSACTIONS]\n";
    ss << "# " << padRight("LOAI", 4) << " | "
       << padRight("ID", wTxId) << " | "
       << padRight("SO_TIEN", wTxAmt) << " | "
       << padRight("NGAY", 10) << " | "
       << padRight("VI", wTxWal) << " | "
       << padRight("DANH_MUC", wTxCat) << " | GHI_CHU\n";
    for (const Transaction* tx : sortedTx) {
        const int typeVal = (tx->getType() == TransactionType::INCOME) ? 1 : 2;
        ss << "  " << padRight(std::to_string(typeVal), 4) << " | "
           << padRight(std::to_string(tx->getId()), wTxId) << " | "
           << padRight(std::to_string(tx->getAmount()), wTxAmt) << " | "
           << padRight(tx->getDate().toFileString(), 10) << " | "
           << padRight(std::to_string(tx->getWalletId()), wTxWal) << " | "
           << padRight(std::to_string(tx->getCategoryId()), wTxCat) << " | "
           << safeTransactionNote(tx->getNote()) << "\n";
    }

    ss << "\n[END]\n";
    return ss.good() && saveFileSafe(userDir + "/account.dat", ss.str());
}

bool FileStorage::savePlan(const std::string& userDir, const BudgetPlan& plan) {
    if (userDir.empty()) return false;
    if (plan.goalName.find_first_of("|\r\n") != std::string::npos ||
        plan.targetDate.find_first_of("|\r\n") != std::string::npos) {
        return false;
    }
    std::ostringstream data;
    data << "budget|" << plan.monthlyBudget << "\n";
    data << "goal|" << plan.goalName << "|" << plan.currentSaved << "|"
         << plan.targetAmount << "|" << plan.targetDate << "\n";
    return saveFileSafe(userDir + "/plan.dat", data.str());
}
