#pragma once

#include <string>

struct BudgetPlan {
    long long monthlyBudget = 0; // Ngân sách chi tiêu tháng (VND)
    std::string goalName;        // Tên mục tiêu tiết kiệm
    long long currentSaved = 0;  // Số tiền đã tiết kiệm được
    long long targetAmount = 0;  // Số tiền mục tiêu
    std::string targetDate;      // Hạn dự kiến (ví dụ: "12/2026")

    bool hasPlan() const {
        return monthlyBudget > 0 || (!goalName.empty() && targetAmount > 0);
    }
};
