#include "file_storage.h"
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

// File cũ có thể chứa khoảng trắng để căn cột.
static std::string trimField(const std::string& text) {
    const size_t first = text.find_first_not_of(" \t\r");
    if (first == std::string::npos) return "";
    return text.substr(first, text.find_last_not_of(" \t\r") - first + 1);
}

// Bỏ qua dòng trống và chú thích của các bản lưu cũ.
static bool readDataLine(std::istream& file, std::string& line) {
    while (std::getline(file, line)) {
        line = trimField(line);
        if (!line.empty() && line.front() != '#') return true;
    }
    return false;
}

// Giữ cả trường trống ở cuối dòng, ví dụ khi giao dịch không có ghi chú.
static std::vector<std::string> splitFields(const std::string& line) {
    std::vector<std::string> fields;
    size_t start = 0;
    while (true) {
        const size_t end = line.find('|', start);
        fields.push_back(trimField(line.substr(start, end - start)));
        if (end == std::string::npos) return fields;
        start = end + 1;
    }
}

static bool atEndOfData(std::istream& file) {
    std::string extra;
    return !readDataLine(file, extra) && !file.bad();
}

// Đọc tài khoản. File cũ không có [USERS] và [END].
bool FileStorage::loadUsers(const std::string& path, LinkedList<User>& users) {
    std::ifstream file(path);
    if (!file) return false;
    users.clear();

    bool needsEnd = false;
    std::string line;
    while (readDataLine(file, line)) {
        if (line == "[USERS]") {
            needsEnd = true;
            continue;
        }
        if (line == "[END]") {
            if (atEndOfData(file)) return true;
            users.clear();
            return false;
        }
        const auto fields = splitFields(line);
        if (fields.size() < 3 || fields[0].empty() || fields[1].empty()) {
            users.clear();
            return false;
        }
        users.pushBack(User(fields[0], fields[1], fields[2]));
    }
    if (needsEnd || file.bad()) {
        users.clear();
        return false;
    }
    return true;
}

static bool readWallet(const std::string& line, LinkedList<Wallet>& wallets) {
    const auto fields = splitFields(line);
    if (fields.size() < 4 || fields[1].empty()) return false;
    try {
        const int id = std::stoi(fields[0]);
        const WalletType type = walletTypeFromInt(std::stoi(fields[2]));
        const long long balance = std::stoll(fields[3]);
        wallets.pushBack(Wallet(id, fields[1], type, balance));
    } catch (...) { return false; }
    return true;
}

static bool readCategory(const std::string& line, LinkedList<Category>& categories) {
    const auto fields = splitFields(line);
    if (fields.size() < 3 || fields[1].empty()) return false;
    try {
        const int id = std::stoi(fields[0]);
        const CategoryType type = categoryTypeFromInt(std::stoi(fields[2]));
        categories.pushBack(Category(id, fields[1], type));
    } catch (...) { return false; }
    return true;
}

static bool readTransactionRow(const std::string& line, LinkedList<Transaction*>& transactions,
                               bool legacy) {
    const auto fields = splitFields(line);
    if (fields.size() < 7) return false;

    Transaction* tx = nullptr;
    try {
        const int type = std::stoi(fields[0]);
        const int id = std::stoi(fields[1]);
        const long long amount = std::stoll(fields[2]);
        const Date date = Date::fromString(fields[3]);
        if (!date.isValid()) return false;

        // Bản cũ đặt ghi chú trước mã ví. Bản mới đặt ghi chú cuối dòng.
        const int walletId = std::stoi(fields[legacy ? 5 : 4]);
        const int categoryId = std::stoi(fields[legacy ? 6 : 5]);
        const std::string& note = fields[legacy ? 4 : 6];
        if (type == 1) tx = new Income(id, amount, date, note, walletId, categoryId);
        else if (type == 2) tx = new Expense(id, amount, date, note, walletId, categoryId);
        else return false;
        transactions.pushBack(tx);
    } catch (...) {
        delete tx;
        return false;
    }
    return true;
}

static bool readPlanRow(const std::string& line, BudgetPlan& plan) {
    const auto fields = splitFields(line);
    if (fields.size() < 5) return false;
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

// Các bản đầu lưu ví, danh mục và giao dịch trong ba file riêng.
bool FileStorage::loadWallets(const std::string& path, LinkedList<Wallet>& wallets) {
    std::ifstream file(path);
    if (!file.is_open()) return false;
    wallets.clear();
    std::string line;
    while (readDataLine(file, line)) {
        if (!readWallet(line, wallets)) return false;
    }
    return !file.bad();
}

bool FileStorage::loadCategories(const std::string& path, LinkedList<Category>& categories) {
    std::ifstream file(path);
    if (!file.is_open()) return false;
    categories.clear();
    std::string line;
    while (readDataLine(file, line)) {
        if (!readCategory(line, categories)) return false;
    }
    return !file.bad();
}

bool FileStorage::loadTransactions(const std::string& path, LinkedList<Transaction*>& transactions) {
    std::ifstream file(path);
    if (!file.is_open()) return false;
    clearOwnedTransactions(transactions);
    std::string line;
    while (readDataLine(file, line)) {
        if (!readTransactionRow(line, transactions, true)) return false;
    }
    return !file.bad();
}

// Tương thích đọc định dạng account.dat phiên bản 1 (MoneyManager|1).
static bool loadLegacyAccountV1(std::ifstream& file, const std::string& userDir,
                                LinkedList<Wallet>& wallets, LinkedList<Category>& categories,
                                LinkedList<Transaction*>& transactions, BudgetPlan& plan) {
    FileStorage::loadPlan(userDir, plan);
    std::string line;
    while (readDataLine(file, line)) {
        if (line == "end") return atEndOfData(file);
        const size_t separator = line.find('|');
        if (separator == std::string::npos) return false;
        const std::string kind = trimField(line.substr(0, separator));
        const std::string record = line.substr(separator + 1);

        if (kind == "wallet") {
            if (!readWallet(record, wallets)) return false;
        } else if (kind == "category") {
            if (!readCategory(record, categories)) return false;
        } else if (kind == "transaction") {
            if (!readTransactionRow(record, transactions, true)) return false;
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

    bool complete = false;
    std::string line;
    while (readDataLine(file, line)) {
        if (section == Section::NONE && line == "MoneyManager|1") {
            complete = loadLegacyAccountV1(file, userDir, wallets, categories, transactions, plan);
            break;
        }
        if (line == "[END]") {
            complete = atEndOfData(file);
            break;
        }
        if (line == "[PLAN]")         { section = Section::PLAN; continue; }
        if (line == "[WALLETS]")      { section = Section::WALLETS; continue; }
        if (line == "[CATEGORIES]")   { section = Section::CATEGORIES; continue; }
        if (line == "[TRANSACTIONS]") { section = Section::TRANSACTIONS; continue; }

        bool ok = false;
        switch (section) {
            case Section::PLAN:         ok = readPlanRow(line, plan); break;
            case Section::WALLETS:      ok = readWallet(line, wallets); break;
            case Section::CATEGORIES:   ok = readCategory(line, categories); break;
            case Section::TRANSACTIONS: ok = readTransactionRow(line, transactions, false); break;
            case Section::NONE: break;
        }
        if (!ok) break;
    }

    // Nếu file bị cắt hoặc có dòng lỗi, không dùng phần dữ liệu đã đọc.
    if (!complete) {
        wallets.clear();
        categories.clear();
        clearOwnedTransactions(transactions);
        plan = BudgetPlan();
    }
    return complete;
}

// Với plan.dat cũ, số tiền để trống hoặc không hợp lệ được xem là 0.
static long long legacyAmount(const std::string& value) {
    try {
        return std::stoll(value);
    } catch (...) {
        return 0;
    }
}

bool FileStorage::loadPlan(const std::string& userDir, BudgetPlan& plan) {
    plan = BudgetPlan();
    if (userDir.empty()) return false;
    std::ifstream file(userDir + "/plan.dat");
    if (!file) return false;

    std::string line;
    while (readDataLine(file, line)) {
        const auto fields = splitFields(line);
        if (fields[0] == "budget" && fields.size() >= 2) {
            plan.monthlyBudget = legacyAmount(fields[1]);
        } else if (fields[0] == "goal" && fields.size() >= 4) {
            plan.goalName = fields[1];
            plan.currentSaved = legacyAmount(fields[2]);
            plan.targetAmount = legacyAmount(fields[3]);
            plan.targetDate = fields.size() >= 5 ? fields[4] : "";
        }
    }
    return !file.bad();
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

static bool validField(const std::string& value) {
    return value.find_first_of("|\r\n") == std::string::npos;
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

// Ghi mỗi bản ghi trên một dòng, các trường cách nhau bằng dấu |.
bool FileStorage::saveUsers(const std::string& path, const LinkedList<User>& users) {
    std::ostringstream out;
    out << "[USERS]\n";
    for (const auto* cur = users.getHead(); cur; cur = cur->next) {
        const User& user = cur->data;
        if (!validField(user.getUsername()) || !validField(user.getPassword()) ||
            !validField(user.getName())) return false;
        out << user.getUsername() << '|' << user.getPassword() << '|' << trimField(user.getName()) << '\n';
    }
    out << "[END]\n";
    return out.good() && saveFileSafe(path, out.str());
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

// Ghi từng nhóm dữ liệu thành bảng trong account.dat.
bool FileStorage::saveAccount(const std::string& userDir, const LinkedList<Wallet>& wallets,
                              const LinkedList<Category>& categories, const LinkedList<Transaction*>& transactions,
                              const BudgetPlan& plan) {
    if (userDir.empty() || !validField(plan.goalName) || !validField(plan.targetDate)) return false;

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
        if (!validField(w.getName())) return false;
        wWalId = std::max(wWalId, std::to_string(w.getId()).size());
        wWalName = std::max(wWalName, utf8CharCount(trimField(w.getName())));
    }

    // 3. Tính độ rộng cột cho [CATEGORIES]
    size_t wCatId = 4;
    size_t wCatName = 28;
    for (const Node<Category>* cur = categories.getHead(); cur != nullptr; cur = cur->next) {
        const Category& c = cur->data;
        if (!validField(c.getName())) return false;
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

// Hỗ trợ ghi plan.dat theo định dạng cũ.
bool FileStorage::savePlan(const std::string& userDir, const BudgetPlan& plan) {
    if (userDir.empty() || !validField(plan.goalName) || !validField(plan.targetDate)) return false;
    std::ostringstream data;
    data << "budget|" << plan.monthlyBudget << "\n";
    data << "goal|" << plan.goalName << "|" << plan.currentSaved << "|"
         << plan.targetAmount << "|" << plan.targetDate << "\n";
    return saveFileSafe(userDir + "/plan.dat", data.str());
}
