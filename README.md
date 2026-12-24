# MoneyManager — PBL2

Ứng dụng quản lý thu chi cá nhân viết bằng C++17 và Qt 6 Widgets. Mỗi tài khoản có danh sách ví, danh mục, giao dịch và kế hoạch tài chính riêng.

## Chạy trên Windows

Dự án dùng Qt 6.12.0 MinGW 64-bit, MinGW 13.1.0, CMake và Ninja. `build.bat` tìm bộ công cụ trong `C:/Qt` hoặc thư mục `Qt` ở ổ đĩa chứa dự án. Có thể đặt `QT_ROOT` và `QT_MINGW_ROOT` nếu cài ở vị trí khác.

Chạy lệnh sau trong PowerShell tại thư mục dự án. Lệnh này tự biên dịch rồi mở ứng dụng.

```powershell
.\run.bat
```

- `.\build.bat` biên dịch ứng dụng và chép các thư viện Qt vào `build/qt/`.
- `.\build.bat core` chỉ biên dịch phần C++ trong `build/core/`.
- Sau khi biên dịch, có thể mở trực tiếp `build/qt/MoneyManager.exe`.

## Dữ liệu

Ứng dụng mặc định lưu dữ liệu trong `data/`. Để dùng thư mục riêng, chạy `.\build\qt\MoneyManager.exe --data-dir=du-lieu-thu` từ thư mục dự án.

Khi chạy lần đầu trên máy mới, chọn **Đăng ký**, đăng nhập rồi tạo ví đầu tiên. Nếu đã có tài khoản trên máy này, đăng nhập như bình thường.

```text
data/
├── .gitignore             # Bỏ qua các tệp ghi tạm (*.tmp-*)
├── users.dat              # Bảng danh sách tài khoản căn cột ([USERS])
└── <tên đăng nhập>/
    └── account.dat        # Hồ sơ tài khoản hợp nhất: [PLAN], [WALLETS], [CATEGORIES], [TRANSACTIONS]
```

Nếu tài khoản chưa có `account.dat` (hoặc đang ở định dạng cũ), ứng dụng vẫn tự động đọc tương thích ngược từ `plan.dat`, `wallets.dat`, `categories.dat` và `transactions.dat`. Lần lưu thành công tiếp theo sẽ ghi hợp nhất ra bảng `account.dat` (các giao dịch mới nhất được xếp ngay ở đầu mục `[TRANSACTIONS]` để tiện đối chiếu).

Khi lưu thay đổi, chương trình ghi toàn bộ hồ sơ vào tệp tạm trước rồi mới thay `account.dat`. Nếu bước lưu lỗi, giao diện nạp lại dữ liệu đã lưu. Để chuyển dữ liệu sang máy khác, đóng ứng dụng và sao lưu cả thư mục `data/`. Giữ bản sao lưu riêng tư vì `users.dat` hiện lưu mật khẩu dưới dạng văn bản.

## Mã nguồn

```text
PBL2/
├── src/
│   ├── core/
│   │   ├── model/          # User, Wallet, Category, Transaction, BudgetPlan
│   │   ├── manager/        # MoneyManager và các lớp quản lý
│   │   ├── file_storage.h, file_storage.cpp
│   │   ├── linked_list.h
│   │   └── utils.h, utils.cpp
│   └── ui/
│       ├── pages/          # Tổng quan, Giao dịch, Ví, Thống kê, Cài đặt
│       ├── dialogs/        # Hộp thoại nhập và xem chi tiết
│       ├── widgets/        # Lịch, biểu đồ và các thành phần dùng lại
│       ├── icons/          # Khai báo chung trong gui_icons.h
│       ├── gui_helpers.h, gui_helpers.cpp
│       ├── login_window.h, login_window.cpp, login_window.ui
│       ├── main_window.h, main_window.cpp, main_window.ui
│       ├── main.cpp        # Điểm vào ứng dụng
│       ├── resources.qrc
│       └── theme.qss
├── data/
├── build/
├── CMakeLists.txt
├── build.bat
├── run.bat
└── README.md
```

- `MoneyManager` điều phối tài khoản, ví, danh mục và giao dịch. `FileStorage` đọc, ghi tệp `.dat`.
- `TransactionManager` kiểm tra số dư theo thời gian trước khi cập nhật. `MoneyManager` gọi kiểm tra trước khi tạo danh mục trong luồng thêm và sửa. Khi có nhiều giao dịch cùng ngày, chương trình tính thu trước chi.
- Bảng giao dịch dùng danh sách liên kết đơn và Selection Sort do nhóm tự cài đặt. Các trang dùng chung `TransactionTotals` để cộng thu, chi. Trang Thống kê tính tổng cho sáu tháng trong một lần duyệt danh sách.
- Mở các tệp `.ui` bằng Qt Designer. `resources.qrc` đóng gói `theme.qss`. CMake tự tạo các tệp `ui_*.h` trong `build/`.
