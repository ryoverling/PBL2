#include "date_picker_field.h"
#include "date_picker_popup.h"
#include "icons/gui_icons.h"
#include <QMouseEvent>
#include <QFocusEvent>
#include <QKeyEvent>
#include <QApplication>
#include <QSignalBlocker>
#include <QStyle>

DatePickerField::DatePickerField(QWidget* parent)
    : DatePickerField(QDate::currentDate(), parent) {}

DatePickerField::DatePickerField(const QDate& initialDate, QWidget* parent)
    : QLineEdit(parent) {
    setPlaceholderText("dd/MM/yyyy");
    setMinimumHeight(40);
    setCursor(Qt::PointingHandCursor);

    m_calendarAction = addAction(GuiIcons::createCalendarIcon(QColor("#1A6BEB")), QLineEdit::TrailingPosition);
    m_calendarAction->setToolTip(QString::fromUtf8("Mở hộp thoại Chọn ngày"));
    connect(m_calendarAction, &QAction::triggered, this, &DatePickerField::openCalendarDialog);
    connect(this, &QLineEdit::textChanged, this, [this]() { readInput(false); });

    setDate(initialDate.isValid() ? initialDate : QDate::currentDate());
}

void DatePickerField::setDate(const QDate& d) {
    {
        QSignalBlocker blocker(this);
        setText(d.toString("dd/MM/yyyy"));
    }
    applyDate(d, false);
}

void DatePickerField::clearDate() {
    setDate(QDate());
}

void DatePickerField::openCalendarDialog() {
    if (!isEnabled() || isReadOnly()) return;

    QDate initial = m_date.isValid() ? m_date : QDate::currentDate();
    DatePickerPopup popup(initial, this);

    QPoint pos = mapToGlobal(QPoint(0, height() + 2));
    QRect screenRect = QApplication::primaryScreen()->availableGeometry();
    if (pos.y() + popup.sizeHint().height() > screenRect.bottom()) {
        pos.setY(mapToGlobal(QPoint(0, 0)).y() - popup.sizeHint().height() - 2);
    }
    popup.move(pos);

    if (popup.exec() == QDialog::Accepted) {
        setDate(popup.getSelectedDate());
    }
}

void DatePickerField::mousePressEvent(QMouseEvent* event) {
    QLineEdit::mousePressEvent(event);
    openCalendarDialog();
}

void DatePickerField::focusOutEvent(QFocusEvent* event) {
    QLineEdit::focusOutEvent(event);
    readInput(true);
}

void DatePickerField::handleDigitInput(QKeyEvent* event) {
    int pos = cursorPosition();
    QString curText = text();

    // Tự động chèn dấu '/' khi người dùng gõ ngày hoặc tháng
    if ((pos == 2 && curText.length() >= 2 && curText[1] != '/') ||
        (pos == 5 && curText.length() >= 5 && curText[4] != '/')) {
        insert("/");
    }

    QLineEdit::keyPressEvent(event);

    QString after = text();
    if (after.length() == 2 && !after.contains('/')) {
        setText(after + "/");
        setCursorPosition(3);
    } else if (after.length() == 5 && after.count('/') == 1) {
        setText(after + "/");
        setCursorPosition(6);
    }
}

void DatePickerField::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Backspace || event->key() == Qt::Key_Delete ||
        event->key() == Qt::Key_Left || event->key() == Qt::Key_Right ||
        event->key() == Qt::Key_Tab || event->key() == Qt::Key_Backtab) {
        QLineEdit::keyPressEvent(event);
        return;
    }

    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
        openCalendarDialog();
        return;
    }

    QString inputChar = event->text();
    if (!inputChar.isEmpty() && inputChar[0].isDigit()) {
        handleDigitInput(event);
        return;
    }

    if (inputChar == "/") {
        QLineEdit::keyPressEvent(event);
        return;
    }

    event->ignore();
}

void DatePickerField::changeEvent(QEvent* event) {
    QLineEdit::changeEvent(event);
    if (event->type() == QEvent::EnabledChange) updateIcon();
}

void DatePickerField::readInput(bool finished) {
    const QString input = text().trimmed();
    const QDate date = QDate::fromString(input, "dd/MM/yyyy");
    // Không giữ ngày cũ khi đang gõ dở hoặc nhập sai.
    bool invalid = !input.isEmpty() && !date.isValid() && (finished || input.size() >= 10);
    if (finished && date.isValid()) setDate(date);
    else applyDate(date, invalid);
}

void DatePickerField::applyDate(const QDate& date, bool hasError) {
    if (m_hasError != hasError) {
        m_hasError = hasError;
        setToolTip(hasError ? "Ngày không hợp lệ. Hãy nhập theo dạng dd/MM/yyyy." : "");
        setProperty("invalid", hasError);
        style()->unpolish(this);
        style()->polish(this);
        updateIcon();
    }
    if (m_date == date) return;
    m_date = date;
    emit dateChanged(m_date);
}

void DatePickerField::updateIcon() {
    if (!m_calendarAction) return;
    QColor color("#1A6BEB");
    if (!isEnabled()) color = QColor("#CBD5E1");
    else if (m_hasError) color = QColor("#EF4444");
    m_calendarAction->setIcon(GuiIcons::createCalendarIcon(color));
}

