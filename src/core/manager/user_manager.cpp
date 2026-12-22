#include "user_manager.h"
#include "file_storage.h"
#include "category_manager.h"
#include "utils.h"
#include <filesystem>
#include <cctype>

namespace fs = std::filesystem;

bool UserManager::loadUsers(const std::string& filePath) {
    std::error_code error;
    if (fs::exists(filePath, error)) return FileStorage::loadUsers(filePath, users);
    if (error) return false;
    users.clear();
    return true;
}

bool UserManager::saveUsers(const std::string& filePath) const {
    return FileStorage::saveUsers(filePath, users);
}

bool UserManager::isValidUsername(const std::string& username) {
    if (username.empty() || username.length() > 20) return false;
    for (char c : username) {
        unsigned char uc = static_cast<unsigned char>(c);
        if (!std::isalnum(uc) && uc != '_') {
            return false;
        }
    }
    return true;
}

bool UserManager::isValidPassword(const std::string& password) {
    if (password.length() < 4) return false;
    for (char c : password) {
        if (c == '|' || c == '\n' || c == '\r') {
            return false;
        }
    }
    return true;
}

RegisterResult UserManager::registerUser(const std::string& username, const std::string& password,
                                         const std::string& name, const std::string& filePath) {
    if (!isValidUsername(username) || !isValidPassword(password) || hasUser(username)) {
        return RegisterResult::INVALID_INPUT;
    }

    std::string displayName = CategoryManager::normalizeName(name);
    if (displayName.empty()) displayName = username;

    users.pushBack(User(username, password, displayName));
    if (saveUsers(filePath)) return RegisterResult::SUCCESS;

    // Cho phép đăng ký lại nếu ghi file thất bại.
    users.removeIf([&](const User& user) { return user.getUsername() == username; });
    return RegisterResult::SAVE_FAILED;
}

bool UserManager::login(const std::string& username, const std::string& password) const {
    const User* u = findByUsername(username);
    if (!u) return false;
    return u->getPassword() == password;
}

bool UserManager::changePassword(const std::string& username, const std::string& oldPassword, const std::string& newPassword) {
    if (!isValidPassword(newPassword)) return false;
    User* u = findByUsername(username);
    if (!u || u->getPassword() != oldPassword) return false;
    u->setPassword(newPassword);
    return true;
}

User* UserManager::findByUsername(const std::string& username) {
    return users.findIf([&](const User& user) {
        return equalsIgnoreCase(user.getUsername(), username);
    });
}

const User* UserManager::findByUsername(const std::string& username) const {
    return users.findIf([&](const User& user) {
        return equalsIgnoreCase(user.getUsername(), username);
    });
}

bool UserManager::hasUser(const std::string& username) const {
    return findByUsername(username) != nullptr;
}
