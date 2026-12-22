#include "transaction_dialog.h"
#include "ui_transaction_dialog.h"
#include "gui_helpers.h"
#include "icons/gui_icons.h"
#include "manager/money_manager.h"
#include <QCompleter>
#include <QButtonGroup>
#include <QLayout>
#include <cstdlib>
#include <QStyle>

TransactionDialog::TransactionDialog(MoneyManager& mm, int txId, QWidget *parent)
    : QDialog(parent), ui(new Ui::TransactionDialog), moneyManager(mm), editingTxId(txId) {
    ui->setupUi(this);
    UiHelper::setupWindowTheme(this);
    setMinimumWidth(540);
    layout()->setSizeConstraint(QLayout::SetFixedSize);
    ui->lblAmountWarning->hide();
    ui->lblCategoryHint->hide();

    auto* typeGroup = new QButtonGroup(this);
    typeGroup->addButton(ui->btnTypeExpense, 0);
    typeGroup->addButton(ui->btnTypeIncome, 1);
    connect(typeGroup, &QButtonGroup::buttonClicked, this, &TransactionDialog::onTypeChanged);
    ui->btnTypeExpense->setText("Khoản chi");
    ui->btnTypeExpense->setIcon(GuiIcons::createArrowDownIcon(QColor("#E0173D")));
    ui->btnTypeIncome->setText("Khoản thu");
    ui->btnTypeIncome->setIcon(GuiIcons::createArrowUpIcon(QColor("#0E8F4F")));
    updateSegmentedStyle();

    ui->edtAmount->addAction(QIcon(GuiIcons::createCoinHeaderIcon()), QLineEdit::TrailingPosition);
    loadWallets();
    ui->lblDialogTitle->setText(txId > 0 ? "Sửa giao dịch" : "Thêm giao dịch mới");
    ui->btnCancel->setIcon(GuiIcons::createTrashIcon(QColor("#5B6B8C")));
    ui->btnSave->setIcon(GuiIcons::createPlusIcon(Qt::white));

    // Dùng lại danh sách của ô chọn khi gợi ý tên danh mục.
    ui->cboCategory->setInsertPolicy(QComboBox::NoInsert);
    QCompleter* comp = ui->cboCategory->completer();
    comp->setCaseSensitivity(Qt::CaseInsensitive);
    comp->setFilterMode(Qt::MatchContains);
    comp->setCompletionMode(QCompleter::PopupCompletion);
    comp->setWrapAround(false);

    const Transaction* tx = txId > 0 ? moneyManager.getTransactionManager().findById(txId) : nullptr;
    if (tx) {
        setupEditData(tx);
    } else {
        loadCategories();
        ui->dteDate->setDate(QDate::currentDate());
    }

    connect(ui->edtAmount, &QLineEdit::textChanged, this, &TransactionDialog::validateLiveInput);
    connect(ui->cboWallet, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &TransactionDialog::validateLiveInput);
    connect(ui->dteDate, &DatePickerField::dateChanged, this, &TransactionDialog::validateLiveInput);
    validateLiveInput();
}

TransactionDialog::~TransactionDialog() {
    delete ui;
}

void TransactionDialog::updateSegmentedStyle() {
    bool isExpense = ui->btnTypeExpense->isChecked();
    ui->btnTypeExpense->setProperty("active", isExpense);
    ui->btnTypeIncome->setProperty("active", !isExpense);
    ui->btnTypeExpense->style()->unpolish(ui->btnTypeExpense);
    ui->btnTypeExpense->style()->polish(ui->btnTypeExpense);
    ui->btnTypeIncome->style()->unpolish(ui->btnTypeIncome);
    ui->btnTypeIncome->style()->polish(ui->btnTypeIncome);
}

void TransactionDialog::onTypeChanged() {
    updateSegmentedStyle();
    loadCategories();
    validateLiveInput();
}

void TransactionDialog::setupEditData(const Transaction* tx) {
    if (tx->getType() == TransactionType::INCOME) ui->btnTypeIncome->setChecked(true);
    else ui->btnTypeExpense->setChecked(true);
    updateSegmentedStyle();
    loadCategories();
    ui->edtAmount->setText(QString::number(tx->getAmount()));
    ui->dteDate->setDate(QDate(tx->getDate().year, tx->getDate().month, tx->getDate().day));
    ui->edtNote->setText(QString::fromStdString(tx->getNote()));
    ui->cboWallet->setCurrentIndex(ui->cboWallet->findData(tx->getWalletId()));
    const Category* category = moneyManager.getCategoryManager().findById(tx->getCategoryId());
    if (category) {
        ui->cboCategory->setEditText(QString::fromStdString(category->getName()));
    }

    // Sửa giao dịch giữ nguyên loại thu hoặc chi.
    ui->btnTypeExpense->setEnabled(false);
    ui->btnTypeIncome->setEnabled(false);
    const QString lockTooltip = "Muốn đổi loại, hãy xóa và thêm giao dịch mới";
    ui->btnTypeExpense->setToolTip(lockTooltip);
    ui->btnTypeIncome->setToolTip(lockTooltip);
}

void TransactionDialog::loadWallets() {
    ui->cboWallet->clear();
    const auto& wallets = moneyManager.getWalletManager().getWallets();
    for (const Node<Wallet>* cur = wallets.getHead(); cur; cur = cur->next) {
        ui->cboWallet->addItem(QString::fromStdString(cur->data.getName()), cur->data.getId());
    }
}

void TransactionDialog::loadCategories() {
    ui->cboCategory->clear();
    const CategoryType type = getCategoryType();
    const auto& categories = moneyManager.getCategoryManager().getCategories();
    for (const Node<Category>* cur = categories.getHead(); cur; cur = cur->next) {
        if (cur->data.getType() == type) {
            ui->cboCategory->addItem(QString::fromStdString(cur->data.getName()), cur->data.getId());
        }
    }
    ui->cboCategory->setEditText("");
    ui->lblCategoryHint->clear();
    ui->lblCategoryHint->hide();
}

const Category* TransactionDialog::findCategory(const QString& name) const {
    const CategoryType type = getCategoryType();
    const auto& categories = moneyManager.getCategoryManager().getCategories();
    for (const Node<Category>* cur = categories.getHead(); cur; cur = cur->next) {
        QString candidate = UiHelper::cleanName(QString::fromStdString(cur->data.getName()));
        if (cur->data.getType() == type && candidate.compare(name, Qt::CaseInsensitive) == 0) {
            return &cur->data;
        }
    }
    return nullptr;
}

void TransactionDialog::on_cboCategory_editTextChanged(const QString& text) {
    QString name = UiHelper::cleanName(text);
    bool existing = name.isEmpty() || findCategory(name);
    ui->lblCategoryHint->setText(existing ? "" : "Danh mục mới sẽ được tạo khi lưu giao dịch");
    ui->lblCategoryHint->setVisible(!existing);
}

void TransactionDialog::validateLiveInput() {
    const Wallet* wallet = moneyManager.getWalletManager().findById(getWalletId());
    long long balance = wallet ? wallet->getBalance() : 0;
    // Sửa khoản chi trên cùng ví thì phải hoàn lại khoản cũ trước khi so sánh.
    if (wallet && editingTxId > 0 && getType() == TransactionType::EXPENSE) {
        const Transaction* oldTx = moneyManager.getTransactionManager().findById(editingTxId);
        if (oldTx && oldTx->getWalletId() == wallet->getId()) balance += oldTx->getAmount();
    }
    const long long amount = getAmount();
    const bool isExpense = getType() == TransactionType::EXPENSE;
    const bool blocked = isExpense && (balance < 0 || amount > balance);
    const QString money = UiHelper::formatMoneyVND(balance);
    QString warning;

    if (balance < 0) {
        ui->lblWalletBalance->setText(QString("⚠ Số dư khả dụng: %1 (Ví đang âm)").arg(money));
        ui->lblWalletBalance->setStyleSheet("color: #EF4765; font-size: 12px; font-weight: 600; padding: 2px 0;");
        if (isExpense) {
            warning = QString("⚠ Ví %1 đang âm %2, cần đối soát dữ liệu trước khi chi thêm")
                          .arg(QString::fromStdString(wallet->getName()), UiHelper::formatMoneyVND(std::abs(balance)));
        } else {
            warning = "ℹ Khoản thu sẽ giúp bù đắp số dư âm của ví này.";
        }
    } else {
        const QString label = isExpense ? "Số dư khả dụng: %1" : "Số dư hiện tại: %1";
        ui->lblWalletBalance->setText(label.arg(money));
        ui->lblWalletBalance->setStyleSheet("color: #536986; font-size: 12px; padding: 2px 0;");
        if (blocked) {
            warning = QString("⚠ Vượt quá số dư khả dụng (còn thiếu %1)")
                          .arg(UiHelper::formatMoneyVND(amount - balance));
        }
    }

    ui->lblAmountWarning->setText(warning);
    if (!warning.isEmpty()) {
        ui->lblAmountWarning->setStyleSheet(blocked
            ? "color: #EF4765; font-size: 12px; font-weight: 600; line-height: 130%;"
            : "color: #059669; font-size: 12px; font-weight: 500;");
    }
    ui->lblAmountWarning->setVisible(!warning.isEmpty());
    ui->btnSave->setEnabled(wallet && amount > 0 && !blocked && ui->dteDate->isValidDate());
}

bool TransactionDialog::validateInputFields(const QString& name) {
    if (getAmount() <= 0 || ui->cboWallet->currentIndex() < 0) {
        UiHelper::showError(this, "Vui lòng nhập số tiền hợp lệ và chọn ví thanh toán.");
        return false;
    }
    if (!ui->dteDate->isValidDate() || !getDate().isValid()) {
        UiHelper::showError(this, "Ngày giao dịch không hợp lệ. Vui lòng kiểm tra lại.");
        return false;
    }
    if (!UiHelper::isValidName(name) || getNote().find('|') != std::string::npos) {
        UiHelper::showError(this, "Danh mục hoặc ghi chú chứa ký tự không hợp lệ.");
        return false;
    }
    return true;
}

void TransactionDialog::on_btnSave_clicked() {
    const QString name = UiHelper::cleanName(ui->cboCategory->currentText());
    if (!validateInputFields(name)) return;
    const Category* category = findCategory(name);
    resolvedCategoryName = category ? category->getName() : name.toStdString();

    BalanceValidationResult valRes;

    if (editingTxId > 0) {
        valRes = moneyManager.validateUpdateTransaction(editingTxId, getAmount(), getDate(), getWalletId());
    } else if (getType() == TransactionType::EXPENSE) {
        // Kiểm tra số dư theo ngày trước khi đóng hộp thoại.
        int id = moneyManager.getTransactionManager().getNextId();
        Expense expense(id, getAmount(), getDate(), "", getWalletId(), 0);
        valRes = moneyManager.validateAddTransaction(expense);
    }

    if (!valRes.isValid) {
        UiHelper::showBalanceError(this, valRes);
        return;
    }

    accept();
}

bool TransactionDialog::applyChanges() const {
    if (result() != QDialog::Accepted) return false;
    if (editingTxId > 0) {
        return moneyManager.updateTransaction(editingTxId, getAmount(), getDate(), getNote(),
                                               getWalletId(), resolvedCategoryName, getCategoryType());
    }

    const int id = moneyManager.getTransactionManager().getNextId();
    Transaction* tx = createTransaction(id);
    if (moneyManager.addTransaction(tx, resolvedCategoryName, getCategoryType())) return true;
    // Chỉ khi thêm thành công thì TransactionManager mới sở hữu giao dịch.
    delete tx;
    return false;
}

CategoryType TransactionDialog::getCategoryType() const {
    return getType() == TransactionType::INCOME ? CategoryType::INCOME : CategoryType::EXPENSE;
}

long long TransactionDialog::getAmount() const {
    QString text = ui->edtAmount->text().trimmed();
    text.remove('.');
    text.remove(',');
    text.remove(' ');
    bool valid = false;
    long long amount = text.toLongLong(&valid);
    return valid ? amount : 0;
}

Date TransactionDialog::getDate() const {
    QDate date = ui->dteDate->date();
    return Date(date.day(), date.month(), date.year());
}

TransactionType TransactionDialog::getType() const {
    return (ui->btnTypeIncome && ui->btnTypeIncome->isChecked()) ? TransactionType::INCOME : TransactionType::EXPENSE;
}

int TransactionDialog::getWalletId() const {
    return ui->cboWallet->currentData().toInt();
}

std::string TransactionDialog::getNote() const {
    return ui->edtNote->text().trimmed().toStdString();
}

void TransactionDialog::on_btnCancel_clicked() {
    reject();
}

Transaction* TransactionDialog::createTransaction(int id) const {
    if (getType() == TransactionType::INCOME) {
        return new Income(id, getAmount(), getDate(), getNote(), getWalletId(), 0);
    }
    return new Expense(id, getAmount(), getDate(), getNote(), getWalletId(), 0);
}
