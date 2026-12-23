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
    for (const Node<Wallet>* cur = wallets.getHead(); cur != nullptr; cur = cur->next) {
        if (cur->data.getId() != excludeId && equalsIgnoreCase(cur->data.getName(), name)) {
            return true;
        }
    }
    return false;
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
    for (Node<Wallet>* cur = wallets.getHead(); cur != nullptr; cur = cur->next) {
        if (cur->data.getId() == id) {
            return wallets.removeNode(cur);
        }
    }
    return false;
}

Wallet* WalletManager::findById(int id) {
    for (Node<Wallet>* cur = wallets.getHead(); cur != nullptr; cur = cur->next) {
        if (cur->data.getId() == id) {
            return &cur->data;
        }
    }
    return nullptr;
}

const Wallet* WalletManager::findById(int id) const {
    for (const Node<Wallet>* cur = wallets.getHead(); cur != nullptr; cur = cur->next) {
        if (cur->data.getId() == id) {
            return &cur->data;
        }
    }
    return nullptr;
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
