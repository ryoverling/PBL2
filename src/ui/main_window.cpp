#include "main_window.h"
#include "ui_main_window.h"
#include "gui_helpers.h"
#include "icons/gui_icons.h"
#include "manager/money_manager.h"
#include "pages/dashboard_page.h"
#include "pages/transaction_page.h"
#include "pages/wallet_page.h"
#include "pages/statistics_page.h"
#include "pages/settings_page.h"

#include <QApplication>
#include <QCloseEvent>
#include <QDate>

MainWindow::MainWindow(MoneyManager& mm, const std::string& userDir, const std::string& baseDir, QWidget *parent)
    : QMainWindow(parent), ui(new Ui::MainWindow), moneyManager(mm),
      userDirectory(userDir), baseDataDirectory(baseDir) {
    ui->setupUi(this);
    UiHelper::setupWindowTheme(this);

    ui->lblAppLogo->setPixmap(GuiIcons::createAppLogoIcon(32).pixmap(32, 32));
    for (auto* button : {ui->btnNavDashboard, ui->btnNavTransactions, ui->btnNavWallets,
                         ui->btnNavStats, ui->btnNavSettings}) {
        button->setIconSize(QSize(22, 22));
    }

    setupPages();
    selectPage(0);
}

MainWindow::~MainWindow() {
    delete ui;
}

void MainWindow::setupPages() {
    pageDashboard = new DashboardPage(moneyManager, userDirectory, *this);
    pageTransactions = new TransactionPage(moneyManager, *this);
    pageWallets = new WalletPage(moneyManager, *this);
    pageStatistics = new StatisticsPage(moneyManager, this);
    pageSettings = new SettingsPage(moneyManager, baseDataDirectory, *this);

    ui->stackedWidget->addWidget(pageDashboard);
    ui->stackedWidget->addWidget(pageTransactions);
    ui->stackedWidget->addWidget(pageWallets);
    ui->stackedWidget->addWidget(pageStatistics);
    ui->stackedWidget->addWidget(pageSettings);
}

void MainWindow::selectPage(int activeIndex) {
    ui->stackedWidget->setCurrentIndex(activeIndex);
    QColor activeColor("#1E6FFF");
    QColor inactiveColor("#5B6B8C");

    ui->btnNavDashboard->setChecked(activeIndex == 0);
    ui->btnNavDashboard->setIcon(GuiIcons::createHomeNavIcon(activeIndex == 0 ? activeColor : inactiveColor));

    ui->btnNavTransactions->setChecked(activeIndex == 1);
    ui->btnNavTransactions->setIcon(GuiIcons::createExchangeNavIcon(activeIndex == 1 ? activeColor : inactiveColor));

    ui->btnNavWallets->setChecked(activeIndex == 2);
    ui->btnNavWallets->setIcon(GuiIcons::createWalletNavIcon(activeIndex == 2 ? activeColor : inactiveColor));

    ui->btnNavStats->setChecked(activeIndex == 3);
    ui->btnNavStats->setIcon(GuiIcons::createStatsNavIcon(activeIndex == 3 ? activeColor : inactiveColor));

    ui->btnNavSettings->setChecked(activeIndex == 4);
    ui->btnNavSettings->setIcon(GuiIcons::createSettingsNavIcon(activeIndex == 4 ? activeColor : inactiveColor));
}

// Nhận thao tác chuyển trang.
void MainWindow::on_btnNavDashboard_clicked() {
    selectPage(0);
    pageDashboard->refreshData();
}

void MainWindow::on_btnNavTransactions_clicked() {
    showTransactions();
}

void MainWindow::on_btnNavWallets_clicked() {
    selectPage(2);
    pageWallets->refreshData();
}

void MainWindow::on_btnNavStats_clicked() {
    selectPage(3);
    pageStatistics->refreshData();
}

void MainWindow::on_btnNavSettings_clicked() {
    selectPage(4);
}

void MainWindow::showTransactions() {
    selectPage(1);
    pageTransactions->refreshData();
}

void MainWindow::showTransactionsWithDate(const Date& date) {
    selectPage(1);
    pageTransactions->filterByDate(QDate(date.year, date.month, date.day));
}

// Lưu thay đổi rồi cập nhật các trang và thông báo kết quả.
void MainWindow::saveAndRefresh(const QString& message) {
    if (moneyManager.saveAll(userDirectory)) {
        refreshAllPages();
        UiHelper::showInfo(this, message);
        return;
    }

    if (moneyManager.loadAll(userDirectory)) {
        refreshAllPages();
        UiHelper::showError(this, "Không lưu được thay đổi. Đã khôi phục dữ liệu đã lưu.");
        return;
    }

    UiHelper::showError(this, "Không lưu và không đọc lại được dữ liệu. Hãy kiểm tra thư mục dữ liệu rồi đăng nhập lại.");
    moneyManager.logout();
    UiHelper::balanceHidden = true;
    performLogout();
}

void MainWindow::refreshAllPages() {
    pageDashboard->refreshData();
    pageTransactions->refreshData();
    pageWallets->refreshData();
    pageStatistics->refreshData();
}

bool MainWindow::isLoggedOut() const {
    return loggedOut;
}

void MainWindow::performLogout() {
    loggedOut = true;
    close();
}

void MainWindow::closeEvent(QCloseEvent *event) {
    if (!loggedOut) QApplication::quit();
    event->accept();
}
