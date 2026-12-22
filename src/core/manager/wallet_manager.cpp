#include "wallet_manager.h"
#include "utils.h"

int WalletManager::getNextId() const {
    int maxId = 0;
    for (Node<Wallet>* cur = wallets.getHead(); cur != nullptr; cur = cur->next) {
        if (cur->data.getId() > maxId) {
            maxId = cur->data.getId();
        }
    }
    return maxId + 1;
}

bool WalletManager::hasWalletName(const std::string& name, int excludeId) const {
    return wallets.findIf([&](const Wallet& wallet) {
        return wallet.getId() != excludeId && equalsIgnoreCase(wallet.getName(), name);
    }) != nullptr;
}

bool WalletManager::addWallet(const std::string& name, WalletType type, long long initialBalance) {
    if (name.empty()) return false;
    if (initialBalance < 0) return false;
    if (hasWalletName(name)) return false;

    int newId = getNextId();
    wallets.pushBack(Wallet(newId, name, type, initialBalance));
    return true;
}

bool WalletManager::updateWallet(int id, const std::string& newName, WalletType newType) {
    if (newName.empty()) return false;
    if (hasWalletName(newName, id)) return false;

    Wallet* w = findById(id);
    if (!w) return false;

    w->setName(newName);
    w->setType(newType);
    return true;
}

bool WalletManager::deleteWallet(int id, bool isUsed) {
    if (isUsed) return false;
    return wallets.removeIf([id](const Wallet& wallet) { return wallet.getId() == id; });
}

Wallet* WalletManager::findById(int id) {
    return wallets.findIf([id](const Wallet& item) { return item.getId() == id; });
}

const Wallet* WalletManager::findById(int id) const {
    return wallets.findIf([id](const Wallet& item) { return item.getId() == id; });
}

long long WalletManager::getTotalBalance() const {
    long long total = 0;
    for (Node<Wallet>* cur = wallets.getHead(); cur != nullptr; cur = cur->next) {
        total += cur->data.getBalance();
    }
    return total;
}

void WalletManager::clear() {
    wallets.clear();
}

LinkedList<Wallet>& WalletManager::getWallets() {
    return wallets;
}

const LinkedList<Wallet>& WalletManager::getWallets() const {
    return wallets;
}
