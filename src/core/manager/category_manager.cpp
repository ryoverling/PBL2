#include "category_manager.h"
#include "utils.h"

// Chuẩn hóa khoảng trắng: cắt đầu đuôi và gộp các khoảng trắng liên tiếp
std::string CategoryManager::normalizeName(const std::string& str) {
    std::string res;
    bool space = false;
    for (char ch : str) {
        if (static_cast<unsigned char>(ch) <= ' ') {
            space = true;
        } else {
            if (space && !res.empty()) res += ' ';
            space = false;
            res += ch;
        }
    }
    return res;
}

int CategoryManager::getNextId() const {
    int maxId = 0;
    for (Node<Category>* cur = categories.getHead(); cur != nullptr; cur = cur->next) {
        if (cur->data.getId() > maxId) {
            maxId = cur->data.getId();
        }
    }
    return maxId + 1;
}

const Category* CategoryManager::findByName(const std::string& normalizedName, CategoryType type) const {
    for (const Node<Category>* cur = categories.getHead(); cur != nullptr; cur = cur->next) {
        if (cur->data.getType() == type &&
            equalsIgnoreCase(normalizeName(cur->data.getName()), normalizedName)) {
            return &cur->data;
        }
    }
    return nullptr;
}

int CategoryManager::findOrCreateCategory(const std::string& name, CategoryType type) {
    const std::string normalized = normalizeName(name);
    if (normalized.empty()) return 0;
    const Category* category = findByName(normalized, type);
    if (category) return category->getId();

    const int id = getNextId();
    categories.pushBack(Category(id, normalized, type));
    return id;
}

Category* CategoryManager::findById(int id) {
    for (Node<Category>* cur = categories.getHead(); cur != nullptr; cur = cur->next) {
        if (cur->data.getId() == id) {
            return &cur->data;
        }
    }
    return nullptr;
}

const Category* CategoryManager::findById(int id) const {
    for (const Node<Category>* cur = categories.getHead(); cur != nullptr; cur = cur->next) {
        if (cur->data.getId() == id) {
            return &cur->data;
        }
    }
    return nullptr;
}

void CategoryManager::clear() {
    categories.clear();
}

LinkedList<Category>& CategoryManager::getCategories() {
    return categories;
}

const LinkedList<Category>& CategoryManager::getCategories() const {
    return categories;
}
