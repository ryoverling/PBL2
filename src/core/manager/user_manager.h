#pragma once

#include <string>
#include "model/user.h"
#include "linked_list.h"

enum class AccountResult { SUCCESS, INVALID_INPUT, SAVE_FAILED };

// Quản lý danh sách tài khoản.
class UserManager {
private:
    LinkedList<User> users;

public:
    UserManager() = default;

    // Bắt đầu với danh sách rỗng nếu chưa có users.dat.
    bool loadUsers(const std::string& filePath);
    bool saveUsers(const std::string& filePath) const;

    // Tên đăng nhập dài 1–20 ký tự, gồm chữ, số hoặc dấu gạch dưới.
    static bool isValidUsername(const std::string& username);

    // Mật khẩu có ít nhất 4 ký tự, không chứa dấu | hoặc xuống dòng.
    static bool isValidPassword(const std::string& password);

    User* findByUsername(const std::string& username);
    const User* findByUsername(const std::string& username) const;
    bool hasUser(const std::string& username) const;

    // Tên đăng nhập phải hợp lệ và chưa được sử dụng.
    AccountResult registerUser(const std::string& username, const std::string& password,
                                const std::string& name, const std::string& filePath);
    bool login(const std::string& username, const std::string& password) const;

    // Giữ lại mật khẩu cũ nếu ghi users.dat thất bại.
    AccountResult changePassword(const std::string& username, const std::string& oldPassword,
                                 const std::string& newPassword, const std::string& filePath);
};
