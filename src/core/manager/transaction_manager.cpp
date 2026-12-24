#include "transaction_manager.h"
#include "utils.h"
#include <vector>
#include <algorithm>

TransactionManager::~TransactionManager() {
    clear();
}

void TransactionManager::clear() {
    // LinkedList chỉ giải phóng các nút, cần xóa từng giao dịch trước.
    for (Node<Transaction*>* cur = transactions.getHead(); cur != nullptr; cur = cur->next) {
        delete cur->data;
    }
    transactions.clear();
}

// Tìm giao dịch và ví cần kiểm tra.
int TransactionManager::getNextId() const {
    int maxId = 0;
    for (Node<Transaction*>* cur = transactions.getHead(); cur != nullptr; cur = cur->next) {
        if (cur->data && cur->data->getId() > maxId) {
            maxId = cur->data->getId();
        }
    }
    return maxId + 1;
}

Transaction* TransactionManager::findById(int id) {
    for (Node<Transaction*>* cur = transactions.getHead(); cur != nullptr; cur = cur->next) {
        if (cur->data && cur->data->getId() == id) {
            return cur->data;
        }
    }
    return nullptr;
}

const Transaction* TransactionManager::findById(int id) const {
    for (const Node<Transaction*>* cur = transactions.getHead(); cur != nullptr; cur = cur->next) {
        if (cur->data && cur->data->getId() == id) {
            return cur->data;
        }
    }
    return nullptr;
}

bool TransactionManager::isWalletUsed(int walletId) const {
    for (const Node<Transaction*>* cur = transactions.getHead(); cur != nullptr; cur = cur->next) {
        if (cur->data && cur->data->getWalletId() == walletId) {
            return true;
        }
    }
    return false;
}

// Kiểm tra số dư theo thứ tự thời gian, chưa thay đổi số tiền trong ví.
long long TransactionManager::getWalletInitialBalance(int walletId, long long currentBalance) const {
    long long sumSigned = 0;
    for (const Node<Transaction*>* cur = transactions.getHead(); cur != nullptr; cur = cur->next) {
        if (cur->data && cur->data->getWalletId() == walletId) {
            sumSigned += cur->data->getSignedAmount();
        }
    }
    return currentBalance - sumSigned;
}

// Cùng ngày, tính thu trước chi. Cùng loại thì xét ID tăng dần.
static bool compareTxChronological(const Transaction* a, const Transaction* b) {
    if (a->getDate() != b->getDate()) return a->getDate() < b->getDate();
    if (a->getType() != b->getType()) return a->getType() == TransactionType::INCOME;
    return a->getId() < b->getId();
}

static void setNegativeWalletError(BalanceValidationResult& res, const Wallet& wallet) {
    res.isValid = false;
    res.errorCode = ValidationErrorCode::WALLET_ALREADY_NEGATIVE;
    res.errorMessage = "Ví " + wallet.getName() + " đang âm " + formatMoney(-wallet.getBalance()) +
                       " đ. Hãy thêm khoản thu hoặc chỉnh số dư ban đầu trước khi chi.";
}

static void setTimelineError(BalanceValidationResult& res) {
    res.isValid = false;
    res.errorCode = ValidationErrorCode::WOULD_GO_NEGATIVE_ON_DATE;
    res.errorMessage = "Thao tác này làm ví " + res.walletName + " âm " +
                       formatMoney(res.shortfall) + " đ vào ngày " + res.violationDate.toString() + ".";
}

//Kiểm tra dòng thời gian của số dư
BalanceValidationResult TransactionManager::validateWalletTimeline(
    int walletId,
    long long initialBalance,
    const LinkedList<Transaction*>& simulatedTxList,
    const std::string& walletName,
    const Transaction* removed,
    const Transaction* added) const {

    BalanceValidationResult res;
    res.walletName = walletName;

    if (initialBalance < 0) {
        res.isValid = false;
        res.shortfall = -initialBalance;
        res.errorMessage = "Số dư ban đầu của ví không hợp lệ (nhỏ hơn 0).";
        return res;
    }

    // Chỉ sắp xếp các con trỏ tạm, giữ nguyên thứ tự và dữ liệu trong danh sách gốc.
    std::vector<const Transaction*> sorted;
    for (auto* cur = simulatedTxList.getHead(); cur; cur = cur->next) {
        const Transaction* tx = cur->data;
        if (!tx) continue;
        // Khi sửa, thay giao dịch cũ tại chỗ. Khi xóa, added là nullptr.
        if (removed && tx->getWalletId() == walletId && tx->getId() == removed->getId()) tx = added;
        if (tx && tx->getWalletId() == walletId) sorted.push_back(tx);
    }
    if (!removed && added && added->getWalletId() == walletId) sorted.push_back(added);
    std::sort(sorted.begin(), sorted.end(), compareTxChronological);

    // Dữ liệu cũ có thể đã âm ở một ngày trong quá khứ. Ghi lại số dư theo ngày
    // để chỉ từ chối thao tác làm tình trạng đó xấu thêm.
    struct DayBalance {
        Date date;
        long long ending;
        long long minimum;
    };
    std::vector<DayBalance> oldDays;
    if (removed || added) {
        std::vector<const Transaction*> oldTransactions;
        for (auto* cur = simulatedTxList.getHead(); cur; cur = cur->next) {
            if (cur->data && cur->data->getWalletId() == walletId) oldTransactions.push_back(cur->data);
        }
        std::sort(oldTransactions.begin(), oldTransactions.end(), compareTxChronological);
        long long oldBalance = initialBalance;
        for (const Transaction* tx : oldTransactions) {
            if (oldDays.empty() || oldDays.back().date != tx->getDate()) {
                oldDays.push_back({tx->getDate(), oldBalance, oldBalance});
            }
            oldBalance += tx->getSignedAmount();
            oldDays.back().ending = oldBalance;
            oldDays.back().minimum = std::min(oldDays.back().minimum, oldBalance);
        }
    }

    long long balance = initialBalance;
    size_t oldDayIndex = 0;
    long long oldEnding = initialBalance;
    for (const Transaction* tx : sorted) {
        const long long before = balance;
        balance += tx->getSignedAmount();
        long long oldMinimum = oldEnding;
        if (removed || added) {
            while (oldDayIndex < oldDays.size() && oldDays[oldDayIndex].date < tx->getDate()) {
                oldEnding = oldDays[oldDayIndex].ending;
                ++oldDayIndex;
            }
            oldMinimum = oldEnding;
            if (oldDayIndex < oldDays.size() && oldDays[oldDayIndex].date == tx->getDate())
                oldMinimum = oldDays[oldDayIndex].minimum;
        }
        if (balance < 0 && (!(removed || added) || balance < oldMinimum)) {
            res.violationDate = tx->getDate();
            res.shortfall = -balance;
            res.requiredAmount = tx->getAmount();
            res.availableBalance = before;
            setTimelineError(res);
            return res;
        }
    }
    res.availableBalance = balance;
    return res;
}

BalanceValidationResult TransactionManager::validateChange(
    const Wallet& wallet, const Transaction* removed, const Transaction* added) const {
    const long long initial = getWalletInitialBalance(wallet.getId(), wallet.getBalance());
    auto res = validateWalletTimeline(wallet.getId(), initial, transactions, wallet.getName(), removed, added);
    if (res.isValid || !added) return res;

    // Phân biệt thiếu ngay ngày nhập với thiếu ở một ngày khác trong lịch sử.
    res.requiredAmount = added->getAmount();
    if (res.violationDate == added->getDate()) {
        res.errorCode = ValidationErrorCode::INSUFFICIENT_FUNDS;
        res.errorMessage = "Số dư ví " + res.walletName + " không đủ: hiện có " +
                           formatMoney(res.availableBalance) + " đ, cần " +
                           formatMoney(res.requiredAmount) + " đ, thiếu " +
                           formatMoney(res.shortfall) + " đ.";
    }
    return res;
}

BalanceValidationResult TransactionManager::validateAdd(const Transaction* tx, const Wallet* wallet) const {
    BalanceValidationResult res;
    if (!tx || !wallet) {
        res.isValid = false;
        res.errorMessage = "Dữ liệu giao dịch hoặc ví không hợp lệ.";
        return res;
    }
    res.walletName = wallet->getName();
    res.requiredAmount = tx->getAmount();
    res.availableBalance = wallet->getBalance();

    if (tx->getAmount() <= 0) {
        res.isValid = false;
        res.errorCode = ValidationErrorCode::INVALID_AMOUNT;
        res.errorMessage = "Số tiền phải lớn hơn 0.";
        return res;
    }
    if (!tx->getDate().isValid()) {
        res.isValid = false;
        res.errorMessage = "Ngày giao dịch không hợp lệ.";
        return res;
    }

    // Luôn cho phép thêm thu để bù số dư âm.
    if (tx->getType() == TransactionType::INCOME) return res;
    if (wallet->getBalance() < 0) {
        setNegativeWalletError(res, *wallet);
        res.shortfall = tx->getAmount() - wallet->getBalance();
        return res;
    }

    res = validateChange(*wallet, nullptr, tx);
    // Giữ mã lỗi theo ngày của thao tác thêm nếu số dư ban đầu đã âm.
    if (!res.isValid && res.errorCode == ValidationErrorCode::NONE) setTimelineError(res);
    return res;
}

BalanceValidationResult TransactionManager::validateUpdate(int id, long long newAmount, const Date& newDate,
                                                           int newWalletId, const Wallet* oldWallet, const Wallet* newWallet) const {
    BalanceValidationResult res;
    const Transaction* oldTx = findById(id);
    if (!oldTx || !oldWallet || !newWallet) {
        res.isValid = false;
        res.errorMessage = "Dữ liệu sửa giao dịch không hợp lệ.";
        return res;
    }
    if (newAmount <= 0) {
        res.isValid = false;
        res.errorCode = ValidationErrorCode::INVALID_AMOUNT;
        res.errorMessage = "Số tiền phải lớn hơn 0.";
        return res;
    }
    if (!newDate.isValid()) {
        res.isValid = false;
        res.errorMessage = "Ngày sửa không hợp lệ.";
        return res;
    }

    const bool isIncome = oldTx->getType() == TransactionType::INCOME;
    const bool decreasesBalance = isIncome ? newAmount < oldTx->getAmount()
                                           : newAmount > oldTx->getAmount();
    if (oldWallet->getId() == newWalletId && oldWallet->getBalance() < 0 && decreasesBalance) {
        setNegativeWalletError(res, *oldWallet);
        return res;
    }

    // Khi chuyển ví, chỉ ví mất khoản thu hoặc nhận khoản chi có thể bị âm thêm.
    const bool sameWallet = oldWallet->getId() == newWallet->getId();
    if (!sameWallet && isIncome) return validateChange(*oldWallet, oldTx, nullptr);
    if (!sameWallet && newWallet->getBalance() < 0) {
        setNegativeWalletError(res, *newWallet);
        return res;
    }

    // Giao dịch tạm chỉ tồn tại trong lúc kiểm tra, chưa thay đổi số dư thật.
    if (isIncome) {
        Income updated(id, newAmount, newDate, "", newWalletId, oldTx->getCategoryId());
        return validateChange(*oldWallet, oldTx, &updated);
    }
    Expense updated(id, newAmount, newDate, "", newWalletId, oldTx->getCategoryId());
    if (sameWallet) return validateChange(*oldWallet, oldTx, &updated);
    return validateChange(*newWallet, nullptr, &updated);
}

BalanceValidationResult TransactionManager::validateDelete(int id, const Wallet* wallet) const {
    BalanceValidationResult res;
    const Transaction* tx = findById(id);
    if (!tx || !wallet) {
        res.isValid = false;
        res.errorMessage = "Không tìm thấy giao dịch hoặc ví để xóa.";
        return res;
    }
    // Xóa khoản chi hoàn tiền vào ví nên không cần kiểm tra lại lịch sử.
    if (tx->getType() == TransactionType::EXPENSE) {
        res.availableBalance = wallet->getBalance();
        return res;
    }
    if (wallet->getBalance() < 0) {
        setNegativeWalletError(res, *wallet);
        return res;
    }

    res = validateChange(*wallet, tx, nullptr);
    if (!res.isValid && res.errorCode == ValidationErrorCode::NONE) setTimelineError(res);
    return res;
}

// Cập nhật số dư và danh sách sau khi các kiểm tra đều đạt.
void TransactionManager::applyToWallet(const Transaction* tx, Wallet* wallet, bool isReverse) {
    if (!tx || !wallet) return;
    long long change = tx->getSignedAmount();
    if (isReverse) change = -change;
    if (change > 0) wallet->deposit(change);
    else if (change < 0) wallet->withdraw(-change);
}

static bool matchesCategory(const Transaction& tx, const Category& category) {
    const bool isIncome = tx.getType() == TransactionType::INCOME;
    return isIncome == (category.getType() == CategoryType::INCOME);
}

bool TransactionManager::addTransaction(Transaction* tx, Wallet* wallet, const Category* category) {
    if (!tx || !wallet || !category) return false;
    if (wallet->getId() != tx->getWalletId()) return false;
    if (category->getId() != tx->getCategoryId()) return false;

    if (!matchesCategory(*tx, *category)) return false;
    if (!validateAdd(tx, wallet).isValid) return false;

    // Cập nhật số dư ví
    applyToWallet(tx, wallet, false);

    transactions.pushBack(tx);
    return true;
}

void TransactionManager::applyUpdatedFields(Transaction* tx, long long amount, const Date& date,
                                             const std::string& note, int walletId, int categoryId,
                                             Wallet* oldWallet, Wallet* newWallet) {
    applyToWallet(tx, oldWallet, true);
    tx->setAmount(amount);
    tx->setDate(date);
    tx->setNote(note);
    tx->setWalletId(walletId);
    tx->setCategoryId(categoryId);
    applyToWallet(tx, newWallet, false);
}

bool TransactionManager::updateTransaction(int id, long long newAmount, const Date& newDate,
                                           const std::string& newNote, int newWalletId, int newCategoryId,
                                           Wallet* oldWallet, Wallet* newWallet, const Category* newCategory) {
    if (!oldWallet || !newWallet || !newCategory) return false;
    if (newWallet->getId() != newWalletId || newCategory->getId() != newCategoryId) return false;

    Transaction* tx = findById(id);
    if (!tx || tx->getWalletId() != oldWallet->getId()) return false;

    if (!matchesCategory(*tx, *newCategory)) return false;
    if (!validateUpdate(id, newAmount, newDate, newWalletId, oldWallet, newWallet).isValid) return false;

    applyUpdatedFields(tx, newAmount, newDate, newNote, newWalletId, newCategoryId,
                       oldWallet, newWallet);
    return true;
}

bool TransactionManager::deleteTransaction(int id, Wallet* wallet) {
    Transaction* tx = findById(id);
    if (!tx) return false;
    if (!wallet || wallet->getId() != tx->getWalletId()) return false;

    if (!validateDelete(id, wallet).isValid) return false;

    // removeNode chỉ xóa nút. TransactionManager sở hữu đối tượng giao dịch.
    Node<Transaction*>* targetNode = nullptr;
    for (Node<Transaction*>* cur = transactions.getHead(); cur != nullptr; cur = cur->next) {
        if (cur->data == tx) {
            targetNode = cur;
            break;
        }
    }
    if (!transactions.removeNode(targetNode)) return false;
    applyToWallet(tx, wallet, true);
    delete tx;
    return true;
}

// Đầu ra là danh sách đã lọc và sắp xếp để hiển thị.
static bool matchesFilter(const Transaction* tx, const Date& fromDate, const Date& toDate,
                          int walletId, int categoryId, int type) {
    if (!tx) return false;
    if (fromDate.isValid() && tx->getDate() < fromDate) return false;
    if (toDate.isValid() && toDate < tx->getDate()) return false;
    if (walletId > 0 && tx->getWalletId() != walletId) return false;
    if (categoryId > 0 && tx->getCategoryId() != categoryId) return false;
    if (type == 1 && tx->getType() != TransactionType::INCOME) return false;
    if (type == 2 && tx->getType() != TransactionType::EXPENSE) return false;
    return true;
}

static bool ngayGiamDan(Transaction* a, Transaction* b) {
    if (!a || !b) return false;
    // Cùng ngày thì hiển thị giao dịch có mã lớn hơn trước.
    if (a->getDate() == b->getDate()) return a->getId() > b->getId();
    return b->getDate() < a->getDate();
}

void TransactionManager::filterTransactions(LinkedList<Transaction*>& outResult,
                                            const Date& fromDate, const Date& toDate,
                                            int walletId, int categoryId, int type) const {
    outResult.clear();
    for (Node<Transaction*>* cur = transactions.getHead(); cur != nullptr; cur = cur->next) {
        Transaction* tx = cur->data;
        if (!matchesFilter(tx, fromDate, toDate, walletId, categoryId, type)) continue;
        outResult.pushBack(tx);
    }
    outResult.selectionSort(ngayGiamDan);
}

LinkedList<Transaction*>& TransactionManager::getTransactions() {
    return transactions;
}

const LinkedList<Transaction*>& TransactionManager::getTransactions() const {
    return transactions;
}
