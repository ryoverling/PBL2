#pragma once

#include <string>
#include "model/category.h"
#include "linked_list.h"

// Quản lý danh mục Thu / Chi (phục vụ tự động tạo/tìm danh mục khi ghi nhận giao dịch)
class CategoryManager {
private:
    LinkedList<Category> categories;

    // Lấy ID tiếp theo = max(id) + 1, danh sách rỗng thì ID = 1
    int getNextId() const;

    const Category* findByName(const std::string& normalizedName, CategoryType type) const;

public:
    CategoryManager() = default;

    // Chuẩn hóa tên: cắt khoảng trắng đầu/cuối, gộp khoảng trắng thừa
    static std::string normalizeName(const std::string& str);

    // Tìm hoặc tạo mới danh mục: chuẩn hóa khoảng trắng, không phân biệt hoa thường
    // Trả về ID danh mục hiện có nếu trùng tên & cùng loại, ngược lại tạo mới và trả về ID mới
    int findOrCreateCategory(const std::string& name, CategoryType type);

    // Tìm danh mục theo ID
    Category* findById(int id);
    const Category* findById(int id) const;

    // Xóa toàn bộ danh sách danh mục
    void clear();

    // Truy xuất danh sách danh mục
    LinkedList<Category>& getCategories();
    const LinkedList<Category>& getCategories() const;
};
