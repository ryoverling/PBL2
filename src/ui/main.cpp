#include <QApplication>
#include <QFile>
#include <QFont>
#include <QPalette>
#include <string>

#include "gui_helpers.h"
#include "manager/money_manager.h"
#include "login_window.h"
#include "main_window.h"

#ifndef DATA_DIR
#define DATA_DIR "data"
#endif

static void initStyle(QApplication& app) {
    QFont appFont("Segoe UI", 10);
    appFont.setStyleHint(QFont::SansSerif);
    app.setFont(appFont);

    QPalette palette = app.palette();
    palette.setColor(QPalette::Window, QColor("#EAF2FF"));
    palette.setColor(QPalette::WindowText, QColor("#0B2A6B"));
    palette.setColor(QPalette::Base, QColor("#FFFFFF"));
    palette.setColor(QPalette::AlternateBase, QColor("#F8FAFD"));
    palette.setColor(QPalette::Highlight, QColor("#1E6FFF"));
    palette.setColor(QPalette::HighlightedText, QColor("#FFFFFF"));
    app.setPalette(palette);

    QFile styleFile(":/theme.qss");
    if (styleFile.open(QFile::ReadOnly | QFile::Text)) {
        app.setStyleSheet(QString::fromUtf8(styleFile.readAll()));
    }
}

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    initStyle(app);

    std::string dataDir = DATA_DIR;
    const QString dataDirOption = "--data-dir=";
    for (const QString& arg : app.arguments()) {
        if (arg.startsWith(dataDirOption)) {
            dataDir = arg.mid(dataDirOption.size()).toStdString();
        }
    }

    // Nạp danh sách tài khoản trước khi mở màn hình đăng nhập.
    MoneyManager mm;
    if (!mm.loadUsers(dataDir)) {
        UiHelper::showError(nullptr, "Không đọc được users.dat. Hãy kiểm tra thư mục dữ liệu.");
        return 1;
    }

    while (true) {
        LoginWindow loginWin(mm, dataDir);
        if (loginWin.exec() != QDialog::Accepted) break;

        // Chỉ nạp dữ liệu của tài khoản vừa đăng nhập.
        std::string userDir = MoneyManager::getUserDataDir(dataDir, mm.getCurrentUsername());
        if (!mm.loadAll(userDir)) {
            UiHelper::showError(nullptr, "Không thể mở dữ liệu tài khoản. Hãy kiểm tra account.dat hoặc bộ tệp dữ liệu cũ.");
            mm.logout();
            continue;
        }

        // Đăng xuất thì quay lại đăng nhập. Đóng cửa sổ thì thoát.
        MainWindow mainWin(mm, userDir, dataDir);
        mainWin.show();
        app.exec();
        if (!mainWin.isLoggedOut()) break;
    }
    return 0;
}
