#include "transaction_page.h"
#include "ui_transaction_page.h"
#include "gui_helpers.h"
#include "icons/gui_icons.h"
#include "main_window.h"
#include "dialogs/transaction_dialog.h"
#include "manager/money_manager.h"

#include <QHeaderView>
#include <QStyledItemDelegate>
#include <QPainter>
#include <QEvent>
#include <QSignalBlocker>

class TypeBadgeDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override {
        if (option.state & QStyle::State_Selected) {
            painter->fillRect(option.rect, option.palette.highlight());
        }

        bool income = index.data().toString().contains("Thu nhập");
        int pillH = 26;
        int pillW = qMin(option.rect.width() - 16, 100);
        int x = option.rect.x() + (option.rect.width() - pillW) / 2;
        int y = option.rect.y() + (option.rect.height() - pillH) / 2;
        QRect pill(x, y, pillW, pillH);

        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(income ? "#E6FAF3" : "#FEECEB"));
        painter->drawRoundedRect(pill, 13, 13);
        painter->setPen(QColor(income ? "#0E8F4F" : "#E0173D"));
        QFont font = painter->font();
        font.setBold(true);
        font.setPointSize(9);
        painter->setFont(font);
        painter->drawText(pill, Qt::AlignCenter, income ? "↑ Thu nhập" : "↓ Chi tiêu");
        painter->restore();
    }
};

TransactionPage::TransactionPage(MoneyManager& mm, MainWindow& mainWin)
    : QWidget(&mainWin), ui(new Ui::TransactionPage), moneyManager(mm), mainWindow(mainWin) {
    ui->setupUi(this);

    UiHelper::applyCardShadows({ui->frmFilter, ui->cardFilteredIncome, ui->cardFilteredExpense,
                                ui->cardFilteredCount, ui->frmTableCard});

    initHeaderAndActions();
    initSummaryCards();
    initTableAndFilters();

    resetDates();
    refreshData();
    updateColumnWidths();
}

TransactionPage::~TransactionPage() { delete ui; }

// Chuẩn bị bảng và các ô chọn.
void TransactionPage::initHeaderAndActions() {
    ui->lblHeaderIcon->setPixmap(GuiIcons::createExchangeBadge(44));
    ui->btnAdd->setText(QString::fromUtf8("Thêm giao dịch"));
    ui->btnAdd->setIcon(GuiIcons::createPlusIcon(Qt::white));
    ui->btnAdd->setIconSize(QSize(14, 14));
    ui->btnAdd->setCursor(Qt::PointingHandCursor);

    ui->btnEdit->setText(QString::fromUtf8("Sửa"));
    ui->btnEdit->setIcon(GuiIcons::createEditIcon(QColor("#0B2A6B")));
    ui->btnEdit->setIconSize(QSize(16, 16));
    ui->btnEdit->setToolTip("Chỉnh sửa giao dịch đang chọn");
    ui->btnEdit->setCursor(Qt::PointingHandCursor);

    ui->btnDelete->setText(QString::fromUtf8("Xóa"));
    ui->btnDelete->setIcon(GuiIcons::createTrashIcon(QColor("#E0173D")));
    ui->btnDelete->setIconSize(QSize(16, 16));
    ui->btnDelete->setToolTip("Xóa giao dịch đang chọn");
    ui->btnDelete->setCursor(Qt::PointingHandCursor);
}

void TransactionPage::initSummaryCards() {
    ui->iconIncomeBadge->setPixmap(GuiIcons::createKpiBadge("income", 44));
    ui->iconExpenseBadge->setPixmap(GuiIcons::createKpiBadge("expense", 44));
    ui->iconCountBadge->setPixmap(GuiIcons::createKpiBadge("count", 44));

    ui->lblIncomeSparkline->setPixmap(GuiIcons::createWaveSparkline(true, 80, 36));
    ui->lblExpenseSparkline->setPixmap(GuiIcons::createWaveSparkline(false, 80, 36));
    ui->lblCountMiniBars->setPixmap(GuiIcons::createMiniBars(80, 36, QColor("#1E6FFF")));
}

void TransactionPage::initTableAndFilters() {
    ui->tblTransactions->setShowGrid(false);
    ui->tblTransactions->setIconSize(QSize(24, 24));
    QHeaderView* header = ui->tblTransactions->horizontalHeader();
    header->setSectionResizeMode(QHeaderView::Fixed);
    header->setFixedHeight(44);
    ui->tblTransactions->setItemDelegateForColumn(0, new TypeBadgeDelegate(ui->tblTransactions));
    ui->tblTransactions->viewport()->installEventFilter(this);
    ui->tblTransactions->setTextElideMode(Qt::ElideRight);
    ui->tblTransactions->verticalHeader()->setVisible(false);
    ui->tblTransactions->verticalHeader()->setDefaultSectionSize(48);

    ui->tblTransactions->horizontalHeaderItem(0)->setIcon(GuiIcons::createSortHeaderIcon());
    ui->tblTransactions->horizontalHeaderItem(1)->setIcon(GuiIcons::createCoinHeaderIcon());
    ui->tblTransactions->horizontalHeaderItem(2)->setIcon(GuiIcons::createCalendarHeaderIcon());
    ui->tblTransactions->horizontalHeaderItem(3)->setIcon(GuiIcons::createWalletHeaderIcon());
    ui->tblTransactions->horizontalHeaderItem(4)->setIcon(GuiIcons::createTagHeaderIcon());
    ui->tblTransactions->horizontalHeaderItem(5)->setIcon(GuiIcons::createNoteHeaderIcon());

    ui->cboType->setItemIcon(0, GuiIcons::createFilterIcon());
    ui->cboType->setItemIcon(1, GuiIcons::createArrowUpIcon());
    ui->cboType->setItemIcon(2, GuiIcons::createArrowDownIcon());

    ui->btnResetFilter->setIcon(GuiIcons::createResetIcon(14, QColor("#1E6FFF")));
    ui->btnResetFilter->setIconSize(QSize(14, 14));
    ui->btnResetFilter->setCursor(Qt::PointingHandCursor);
}

void TransactionPage::loadWalletFilter() {
    QSignalBlocker blocker(ui->cboWallet);
    int id = ui->cboWallet->currentData().toInt();
    ui->cboWallet->clear();
    ui->cboWallet->addItem(GuiIcons::createWalletIcon(), "Ví: Tất cả", 0);
    const LinkedList<Wallet>& wallets = moneyManager.getWalletManager().getWallets();
    for (const Node<Wallet>* cur = wallets.getHead(); cur; cur = cur->next) {
        QString walletName = QString::fromStdString(cur->data.getName());
        QString display = UiHelper::getWalletIcon(cur->data.getType()) + "  " + walletName;
        ui->cboWallet->addItem(display, cur->data.getId());
    }
    int index = ui->cboWallet->findData(id);
    ui->cboWallet->setCurrentIndex(index < 0 ? 0 : index);
}

void TransactionPage::loadCategoryFilter() {
    QSignalBlocker blocker(ui->cboCategory);
    int id = ui->cboCategory->currentData().toInt();
    ui->cboCategory->clear();
    ui->cboCategory->addItem(GuiIcons::createTagIcon(), "Danh mục: Tất cả", 0);
    const LinkedList<Category>& categories = moneyManager.getCategoryManager().getCategories();
    for (const Node<Category>* cur = categories.getHead(); cur; cur = cur->next) {
        QString categoryName = QString::fromStdString(cur->data.getName());
        QString display = UiHelper::getCategoryIcon(categoryName) + "  " + categoryName;
        ui->cboCategory->addItem(display, cur->data.getId());
    }
    int index = ui->cboCategory->findData(id);
    ui->cboCategory->setCurrentIndex(index < 0 ? 0 : index);
}

// Đầu vào gồm dòng đang chọn và các điều kiện lọc.
int TransactionPage::getSelectedTxId() {
    QModelIndexList rows = ui->tblTransactions->selectionModel()->selectedRows();
    if (rows.size() != 1) return -1;
    QTableWidgetItem* item = ui->tblTransactions->item(rows.first().row(), 0);
    return item ? item->data(Qt::UserRole).toInt() : -1;
}

void TransactionPage::on_tblTransactions_itemSelectionChanged() {
    bool selected = getSelectedTxId() > 0;
    ui->btnEdit->setEnabled(selected);
    ui->btnDelete->setEnabled(selected);
}

bool TransactionPage::loadFilteredTransactions(LinkedList<Transaction*>& list) {
    QDate from = ui->dteFrom->date(), to = ui->dteTo->date();
    bool useDate = from.isValid() && to.isValid();
    Date first = useDate ? Date(from.day(), from.month(), from.year()) : Date(0, 0, 0);
    Date last = useDate ? Date(to.day(), to.month(), to.year()) : Date(0, 0, 0);
    return moneyManager.getFilteredTransactions(list, first, last,
        ui->cboWallet->currentData().toInt(), ui->cboCategory->currentData().toInt(), ui->cboType->currentIndex());
}

void TransactionPage::clearQuickFilterChip() {
    if (!ui->quickFilterGroup->checkedButton()) return;
    ui->quickFilterGroup->setExclusive(false);
    ui->quickFilterGroup->checkedButton()->setChecked(false);
    ui->quickFilterGroup->setExclusive(true);
}

void TransactionPage::applyQuickDateRange(const QDate& from, const QDate& to) {
    QSignalBlocker fromBlocker(ui->dteFrom);
    QSignalBlocker toBlocker(ui->dteTo);
    if (from.isValid() && to.isValid()) {
        ui->dteFrom->setDate(from);
        ui->dteTo->setDate(to);
    } else {
        ui->dteFrom->clearDate();
        ui->dteTo->clearDate();
    }
    populateTable();
}

void TransactionPage::filterByDate(const QDate& date) {
    clearQuickFilterChip();
    applyQuickDateRange(date, date);
}

void TransactionPage::on_btnQuickAll_clicked() { applyQuickDateRange(QDate(), QDate()); }

void TransactionPage::on_btnQuickThisMonth_clicked() {
    QDate today = QDate::currentDate();
    QDate first(today.year(), today.month(), 1);
    applyQuickDateRange(first, first.addMonths(1).addDays(-1));
}

void TransactionPage::on_btnQuickLastMonth_clicked() {
    QDate thisMonth = QDate::currentDate();
    QDate first = QDate(thisMonth.year(), thisMonth.month(), 1).addMonths(-1);
    applyQuickDateRange(first, first.addMonths(1).addDays(-1));
}

void TransactionPage::on_btnQuickSevenDays_clicked() {
    QDate today = QDate::currentDate();
    applyQuickDateRange(today.addDays(-6), today);
}

void TransactionPage::resetDates() {
    QSignalBlocker first(ui->dteFrom);
    QSignalBlocker last(ui->dteTo);
    ui->dteFrom->clearDate();
    ui->dteTo->clearDate();
}

void TransactionPage::on_btnResetFilter_clicked() {
    QSignalBlocker keyword(ui->edtKeyword);
    QSignalBlocker type(ui->cboType);
    QSignalBlocker wallet(ui->cboWallet);
    QSignalBlocker category(ui->cboCategory);
    ui->edtKeyword->clear();
    ui->cboType->setCurrentIndex(0);
    ui->cboWallet->setCurrentIndex(0);
    ui->cboCategory->setCurrentIndex(0);
    resetDates();
    ui->btnQuickAll->setChecked(true);
    populateTable();
}

void TransactionPage::on_dteFrom_dateChanged(const QDate& from) {
    if (from.isValid() && ui->dteTo->date().isValid() && from > ui->dteTo->date()) {
        QSignalBlocker blocker(ui->dteTo);
        ui->dteTo->setDate(from);
    }
    clearQuickFilterChip();
    populateTable();
}

void TransactionPage::on_dteTo_dateChanged(const QDate& to) {
    if (to.isValid() && ui->dteFrom->date().isValid() && to < ui->dteFrom->date()) {
        QSignalBlocker blocker(ui->dteFrom);
        ui->dteFrom->setDate(to);
    }
    clearQuickFilterChip();
    populateTable();
}

void TransactionPage::on_cboType_currentIndexChanged(int) { populateTable(); }
void TransactionPage::on_cboWallet_currentIndexChanged(int) { populateTable(); }
void TransactionPage::on_cboCategory_currentIndexChanged(int) { populateTable(); }
void TransactionPage::on_edtKeyword_textChanged(const QString&) { populateTable(); }

// Xử lý yêu cầu thêm, sửa và xóa. Hủy hộp thoại thì giữ nguyên dữ liệu.
void TransactionPage::on_btnAdd_clicked() {
    TransactionDialog dialog(moneyManager, -1, this);
    if (dialog.exec() != QDialog::Accepted) return;
    if (moneyManager.applyTransaction(dialog.getInput())) {
        mainWindow.saveAndRefresh("Đã lưu giao dịch.");
    } else {
        UiHelper::showError(this, "Không thể thêm giao dịch (số dư ví không đủ hoặc dữ liệu không hợp lệ).");
    }
}

void TransactionPage::on_btnEdit_clicked() {
    int id = getSelectedTxId();
    if (id < 0) return;
    TransactionDialog dialog(moneyManager, id, this);
    if (dialog.exec() != QDialog::Accepted) return;
    if (moneyManager.applyTransaction(dialog.getInput())) {
        mainWindow.saveAndRefresh("Đã lưu giao dịch.");
    } else {
        UiHelper::showError(this, "Không thể cập nhật giao dịch (vi phạm bất biến số dư hoặc lỗi dữ liệu).");
    }
}

void TransactionPage::on_btnDelete_clicked() {
    int id = getSelectedTxId();
    if (id < 0) return;
    const Transaction* tx = moneyManager.getTransactionManager().findById(id);
    if (!tx) return;

    BalanceValidationResult valRes = moneyManager.validateDeleteTransaction(id);
    if (!valRes.isValid) {
        UiHelper::showBalanceError(this, valRes);
        return;
    }

    QString type = tx->getType() == TransactionType::INCOME ? "Thu" : "Chi";
    QString note = tx->getNote().empty() ? "Không có" : QString::fromStdString(tx->getNote());
    QString message = QString("%1 | %2 | %3\nGhi chú: %4\n\nXóa giao dịch này?")
        .arg(type).arg(UiHelper::formatDate(tx->getDate())).arg(UiHelper::formatMoneyVND(tx->getAmount())).arg(note);
    if (!UiHelper::askConfirmation(this, "Xác nhận xóa", message)) return;
    if (moneyManager.deleteTransaction(id)) {
        mainWindow.saveAndRefresh("Đã lưu giao dịch.");
    } else {
        UiHelper::showError(this, "Không thể xóa giao dịch.");
    }
}

// Đầu ra gồm bảng giao dịch, số dòng, tổng thu và tổng chi.
void TransactionPage::refreshData() {
    loadWalletFilter();
    loadCategoryFilter();
    populateTable();
}

void TransactionPage::populateTable() {
    LinkedList<Transaction*> list;
    bool validRange = loadFilteredTransactions(list);
    const QString keyword = ui->edtKeyword->text().trimmed();

    ui->tblTransactions->setRowCount(0);
    ui->tblTransactions->clearSpans();
    TransactionTotals totals;
    // Qt tìm được chữ tiếng Việt có dấu. Chỉ cộng tiền của các dòng sẽ hiện.
    for (const Node<Transaction*>* cur = list.getHead(); cur; cur = cur->next) {
        if (!cur->data) continue;
        if (!QString::fromStdString(cur->data->getNote()).contains(keyword, Qt::CaseInsensitive)) continue;
        totals.add(*cur->data);
        addTxRow(cur->data);
    }
    if (totals.count == 0) showEmptyTable(!validRange);
    updateSummary(totals);
    on_tblTransactions_itemSelectionChanged();
}

void TransactionPage::updateSummary(const TransactionTotals& totals) {
    ui->lblFilteredIncome->setText(UiHelper::formatMoneyVND(totals.income));
    ui->lblFilteredExpense->setText(UiHelper::formatMoneyVND(totals.expense));
    ui->lblFilteredCount->setText(QString::number(totals.count));
}

void TransactionPage::showEmptyTable(bool dateInvalid) {
    ui->tblTransactions->setRowCount(1);
    ui->tblTransactions->setSpan(0, 0, 1, 6);
    QString msg = dateInvalid
        ? "Khoảng ngày không hợp lệ: 'Từ ngày' phải trước hoặc bằng 'Đến ngày'"
        : "Không có giao dịch phù hợp với bộ lọc";
    QTableWidgetItem* item = new QTableWidgetItem(msg);
    item->setTextAlignment(Qt::AlignCenter);
    if (dateInvalid) item->setForeground(QColor("#E0173D"));
    else item->setForeground(QColor("#5B6B8C"));
    ui->tblTransactions->setItem(0, 0, item);
}

static QTableWidgetItem* noteItem(const Transaction* tx) {
    QString note = QString::fromStdString(tx->getNote());
    QTableWidgetItem* item = new QTableWidgetItem(note);
    item->setToolTip(note);
    item->setForeground(QColor("#5B6B8C"));
    return item;
}

void TransactionPage::addTxRow(const Transaction* tx) {
    int row = ui->tblTransactions->rowCount();
    ui->tblTransactions->insertRow(row);
    bool income = tx->getType() == TransactionType::INCOME;
    const Wallet* wallet = moneyManager.getWalletManager().findById(tx->getWalletId());
    const Category* category = moneyManager.getCategoryManager().findById(tx->getCategoryId());

    // Cột 0: Loại (TypeBadgeDelegate vẽ pill)
    QTableWidgetItem* type = new QTableWidgetItem(income ? "↑ Thu nhập" : "↓ Chi tiêu");
    type->setData(Qt::UserRole, tx->getId());

    // Cột 1: Số tiền
    QString prefix = income ? "↑ + " : "↓ - ";
    QTableWidgetItem* amount = new QTableWidgetItem(prefix + UiHelper::formatMoneyVND(tx->getAmount()));
    amount->setForeground(income ? UiHelper::colorIncome() : UiHelper::colorExpense());
    QFont amountFont = amount->font();
    amountFont.setBold(true);
    amount->setFont(amountFont);
    amount->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);

    // Cột 2: Ngày
    QTableWidgetItem* dateItem = new QTableWidgetItem(UiHelper::formatDate(tx->getDate()));
    dateItem->setForeground(QColor("#0B2A6B"));

    // Cột 3: Ví (Badge vuông nhỏ bo góc pastel + tên)
    QString walletName = wallet ? QString::fromStdString(wallet->getName()) : "Ví khác";
    QTableWidgetItem* walletItem = new QTableWidgetItem(walletName);
    walletItem->setIcon(QIcon(GuiIcons::createWalletBadgeIcon(walletName, wallet ? wallet->getType() : WalletType::OTHER, 24)));
    walletItem->setForeground(QColor("#0B2A6B"));

    // Cột 4: Danh mục (Badge tròn màu pastel + tên)
    QString categoryName = category ? QString::fromStdString(category->getName()) : "Khác";
    QTableWidgetItem* catItem = new QTableWidgetItem(categoryName);
    catItem->setIcon(GuiIcons::createCategoryCircleIcon(categoryName, 24));
    catItem->setForeground(QColor("#0B2A6B"));

    ui->tblTransactions->setItem(row, 0, type);
    ui->tblTransactions->setItem(row, 1, amount);
    ui->tblTransactions->setItem(row, 2, dateItem);
    ui->tblTransactions->setItem(row, 3, walletItem);
    ui->tblTransactions->setItem(row, 4, catItem);
    ui->tblTransactions->setItem(row, 5, noteItem(tx));
}

void TransactionPage::updateColumnWidths() {
    int width = ui->tblTransactions->viewport()->width();
    if (width < 500) return;
    const int share[5] = {14, 20, 14, 18, 18};
    int used = 0;
    for (int i = 0; i < 5; ++i) {
        int column = width * share[i] / 100;
        ui->tblTransactions->setColumnWidth(i, column);
        used += column;
    }
    ui->tblTransactions->setColumnWidth(5, width - used);
}

void TransactionPage::resizeEvent(QResizeEvent *event) {
    QWidget::resizeEvent(event);
    updateColumnWidths();
}

bool TransactionPage::eventFilter(QObject *watched, QEvent *event) {
    if (watched == ui->tblTransactions->viewport() && event->type() == QEvent::Resize) {
        updateColumnWidths();
    }
    return QWidget::eventFilter(watched, event);
}
