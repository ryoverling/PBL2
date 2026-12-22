#include "wallet.h"

WalletType walletTypeFromInt(int typeVal) {
    switch (typeVal) {
        case 1: return WalletType::CASH;
        case 2: return WalletType::BANK;
        case 3: return WalletType::EWALLET;
        default: return WalletType::OTHER;
    }
}

Wallet::Wallet(int id, std::string name, WalletType type, long long balance)
    : id(id), name(name), type(type), balance(balance) {}

int Wallet::getId() const { return id; }
std::string Wallet::getName() const { return name; }
WalletType Wallet::getType() const { return type; }
long long Wallet::getBalance() const { return balance; }

void Wallet::setName(const std::string& newName) { name = newName; }
void Wallet::setType(WalletType newType) { type = newType; }

bool Wallet::deposit(long long amount) {
    if (amount <= 0) return false;
    balance += amount;
    return true;
}

bool Wallet::withdraw(long long amount) {
    if (amount <= 0) return false;
    balance -= amount;
    return true;
}
