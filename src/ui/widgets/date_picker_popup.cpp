#include "date_picker_popup.h"
#include "gui_helpers.h"
#include <QGridLayout>
#include <QLabel>
#include <QVBoxLayout>
#include <QKeyEvent>
#include <QPainter>
#include <QPixmap>

// Biểu tượng chevron vector cho 2 nút điều hướng
QIcon DatePickerPopup::makeChevronIcon(bool left) {
    QPixmap pix(24, 24);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor("#1E293B"), 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    if (left) {
        QPointF points[3] = { QPointF(14, 7), QPointF(9, 12), QPointF(14, 17) };
        p.drawPolyline(points, 3);
    } else {
        QPointF points[3] = { QPointF(10, 7), QPointF(15, 12), QPointF(10, 17) };
        p.drawPolyline(points, 3);
    }
    return QIcon(pix);
}

bool DatePickerPopup::selectMonthYear(QWidget* parent, int& inOutMonth, int& inOutYear, const QString& title) {
    if (inOutYear < 1900 || inOutYear > 2200) inOutYear = QDate::currentDate().year();
    if (inOutMonth < 1 || inOutMonth > 12) inOutMonth = QDate::currentDate().month();

    DatePickerPopup popup(QDate(inOutYear, inOutMonth, 1), parent);
    popup.setWindowTitle(title.isEmpty() ? "Chọn ngày" : title);
    if (popup.exec() == QDialog::Accepted) {
        inOutMonth = popup.selectedDate.month();
        inOutYear = popup.selectedDate.year();
        return true;
    }
    return false;
}

DatePickerPopup::DatePickerPopup(const QDate& initialDate, QWidget* parent)
    : QDialog(parent),
      selectedDate(initialDate.isValid() ? initialDate : QDate::currentDate()),
      displayMonth(selectedDate.month()),
      displayYear(selectedDate.year()),
      decadeStartYear((selectedDate.year() / 12) * 12),
      currentMode(ViewMode::Days) {

    setWindowTitle("Chọn ngày");
    setMinimumWidth(360);
    resize(380, 480);
    UiHelper::setupWindowTheme(this);

    setupUi();
    setViewMode(ViewMode::Days);
}

void DatePickerPopup::setSelectedDate(const QDate& date) {
    if (!date.isValid()) return;
    selectedDate = date;
    displayMonth = date.month();
    displayYear = date.year();
    decadeStartYear = (date.year() / 12) * 12;
    updateDaysGrid();
    updateMonthsGrid();
    updateHeader();
}

void DatePickerPopup::setupHeaderRow(QVBoxLayout* mainLayout) {
    auto* headerLayout = new QHBoxLayout();
    headerLayout->setSpacing(8);

    auto* btnPrev = new QPushButton(this);
    btnPrev->setObjectName("btnPrevMonth");
    btnPrev->setIcon(makeChevronIcon(true));
    btnPrev->setIconSize(QSize(18, 18));
    btnPrev->setFixedSize(38, 38);
    btnPrev->setCursor(Qt::PointingHandCursor);

    btnTitle = new QPushButton(this);
    btnTitle->setObjectName("btnTitle");
    btnTitle->setMinimumHeight(38);
    btnTitle->setCursor(Qt::PointingHandCursor);
    btnTitle->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

    auto* btnNext = new QPushButton(this);
    btnNext->setObjectName("btnNextMonth");
    btnNext->setIcon(makeChevronIcon(false));
    btnNext->setIconSize(QSize(18, 18));
    btnNext->setFixedSize(38, 38);
    btnNext->setCursor(Qt::PointingHandCursor);

    headerLayout->addWidget(btnPrev);
    headerLayout->addWidget(btnTitle);
    headerLayout->addWidget(btnNext);
    mainLayout->addLayout(headerLayout);

    connect(btnPrev, &QPushButton::clicked, this, [this]() { navigate(-1); });
    connect(btnNext, &QPushButton::clicked, this, [this]() { navigate(1); });
    connect(btnTitle, &QPushButton::clicked, this, &DatePickerPopup::onTitleClicked);
}

void DatePickerPopup::setupFooterRow(QVBoxLayout* mainLayout) {
    auto* footerLayout = new QHBoxLayout();
    footerLayout->setSpacing(12);

    auto* btnToday = new QPushButton("Hôm nay", this);
    btnToday->setObjectName("btnToday");
    btnToday->setFixedHeight(40);
    btnToday->setCursor(Qt::PointingHandCursor);

    auto* btnCancel = new QPushButton("Đóng", this);
    btnCancel->setObjectName("btnPopupCancel");
    btnCancel->setFixedHeight(40);
    btnCancel->setMinimumWidth(82);
    btnCancel->setCursor(Qt::PointingHandCursor);

    auto* btnSelect = new QPushButton("Chọn", this);
    btnSelect->setObjectName("btnPopupSelect");
    btnSelect->setFixedHeight(40);
    btnSelect->setMinimumWidth(88);
    btnSelect->setCursor(Qt::PointingHandCursor);

    footerLayout->addWidget(btnToday);
    footerLayout->addStretch(1);
    footerLayout->addWidget(btnCancel);
    footerLayout->addWidget(btnSelect);
    mainLayout->addLayout(footerLayout);

    connect(btnToday, &QPushButton::clicked, this, &DatePickerPopup::onTodayClicked);
    connect(btnCancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(btnSelect, &QPushButton::clicked, this, &QDialog::accept);
}

void DatePickerPopup::setupUi() {
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(20, 16, 20, 18);
    mainLayout->setSpacing(10);

    setupHeaderRow(mainLayout);

    // Stacked widget cho 3 chế độ xem (Ngày, Tháng, Năm)
    stackViews = new QStackedWidget(this);
    setupDaysView();
    stackViews->addWidget(pageDays);
    setupMonthYearView(ViewMode::Months);
    setupMonthYearView(ViewMode::Years);
    mainLayout->addWidget(stackViews, 1);

    setupFooterRow(mainLayout);
}

void DatePickerPopup::setupWeekdayHeader(QVBoxLayout* layout) {
    auto* daysHeaderLayout = new QHBoxLayout();
    daysHeaderLayout->setSpacing(4);
    static const char* weekdays[7] = {"T2", "T3", "T4", "T5", "T6", "T7", "CN"};
    for (int i = 0; i < 7; ++i) {
        QLabel* lbl = new QLabel(QString::fromUtf8(weekdays[i]), pageDays);
        lbl->setAlignment(Qt::AlignCenter);
        lbl->setFont(QFont("Segoe UI", 10, QFont::DemiBold));
        lbl->setStyleSheet(i == 6 ? "color: #E0173D; font-weight: 700; font-size: 13px;" : "color: #5B6B8C; font-weight: 600; font-size: 13px;");
        daysHeaderLayout->addWidget(lbl, 1);
    }
    layout->addLayout(daysHeaderLayout);
}

void DatePickerPopup::onDayButtonClicked(int idx) {
    selectedDate = dayButtonDates[idx];
    displayMonth = selectedDate.month();
    displayYear = selectedDate.year();
    updateDaysGrid();
    updateHeader();
}

void DatePickerPopup::onMonthButtonClicked(int monthNum) {
    displayMonth = monthNum;
    int daysInM = QDate(displayYear, displayMonth, 1).daysInMonth();
    int day = qBound(1, selectedDate.day(), daysInM);
    selectedDate = QDate(displayYear, displayMonth, day);
    setViewMode(ViewMode::Days);
}

void DatePickerPopup::onYearButtonClicked(int year) {
    displayYear = year;
    setViewMode(ViewMode::Months);
}

void DatePickerPopup::setupDaysView() {
    pageDays = new QWidget(this);
    auto* layout = new QVBoxLayout(pageDays);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    setupWeekdayHeader(layout);

    // Lưới 6 hàng x 7 cột các ngày (spacing 4px)
    auto* daysGrid = new QGridLayout();
    daysGrid->setSpacing(4);
    for (int r = 0; r < 6; ++r) {
        daysGrid->setRowStretch(r, 1);
        for (int c = 0; c < 7; ++c) {
            if (r == 0) daysGrid->setColumnStretch(c, 1);
            int idx = r * 7 + c;
            auto* btn = new QPushButton(pageDays);
            btn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
            btn->setMinimumSize(40, 40);
            btn->setCursor(Qt::PointingHandCursor);
            connect(btn, &QPushButton::clicked, this, [this, idx]() { onDayButtonClicked(idx); });
            daysGrid->addWidget(btn, r, c);
            dayButtons[idx] = btn;
        }
    }
    layout->addLayout(daysGrid);
}

// Cả hai trang đều có 12 nút, bố trí thành 4 hàng và 3 cột.
void DatePickerPopup::setupMonthYearView(ViewMode mode) {
    auto* page = new QWidget(this);
    auto* grid = new QGridLayout(page);
    grid->setContentsMargins(0, 8, 0, 8);
    grid->setSpacing(10);
    for (int c = 0; c < 3; ++c) grid->setColumnStretch(c, 1);
    for (int r = 0; r < 4; ++r) grid->setRowStretch(r, 1);

    for (int i = 0; i < 12; ++i) {
        auto* btn = new QPushButton(page);
        btn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        btn->setMinimumHeight(44);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setFont(QFont("Segoe UI", 10, QFont::DemiBold));
        if (mode == ViewMode::Months) {
            monthButtons[i] = btn;
            btn->setText(QString("Tháng %1").arg(i + 1));
            connect(btn, &QPushButton::clicked, this, [this, i]() { onMonthButtonClicked(i + 1); });
        } else {
            yearButtons[i] = btn;
            // Nhóm năm có thể đổi sau khi tạo nút. Tính năm tại thời điểm bấm.
            connect(btn, &QPushButton::clicked, this, [this, i]() { onYearButtonClicked(decadeStartYear + i); });
        }
        grid->addWidget(btn, i / 3, i % 3);
    }
    stackViews->addWidget(page);
}

void DatePickerPopup::setViewMode(ViewMode mode) {
    currentMode = mode;
    stackViews->setCurrentIndex(static_cast<int>(mode));
    updateHeader();

    if (mode == ViewMode::Days) {
        updateDaysGrid();
    } else if (mode == ViewMode::Months) {
        updateMonthsGrid();
    } else if (mode == ViewMode::Years) {
        updateYearsGrid();
    }
}

void DatePickerPopup::updateHeader() {
    if (currentMode == ViewMode::Days) {
        btnTitle->setText(QString("Tháng %1, %2").arg(displayMonth).arg(displayYear));
    } else if (currentMode == ViewMode::Months) {
        btnTitle->setText(QString("Năm %1  ▾").arg(displayYear));
    } else if (currentMode == ViewMode::Years) {
        btnTitle->setText(QString("%1 – %2").arg(decadeStartYear).arg(decadeStartYear + 11));
    }
}

QString DatePickerPopup::getDayButtonStyle(bool isSelected, bool isCurrentMonth, bool isSunday, bool isToday) {
    if (isSelected) {
        return "QPushButton { background-color: #1E6FFF; color: #FFFFFF; font-weight: 700; border-radius: 10px; border: none; font-size: 14px; padding: 0; }";
    }
    if (!isCurrentMonth) {
        return "QPushButton { background-color: transparent; color: #A0AEC0; border: none; border-radius: 10px; font-size: 14px; padding: 0; } QPushButton:hover { background-color: #EBF3FE; color: #1E6FFF; }";
    }
    if (isSunday) {
        return "QPushButton { background-color: transparent; color: #E0173D; font-weight: 600; border: none; border-radius: 10px; font-size: 14px; padding: 0; } QPushButton:hover { background-color: #EBF3FE; color: #1E6FFF; }";
    }
    if (isToday) {
        return "QPushButton { background-color: #EBF3FE; color: #1E6FFF; font-weight: 700; border-radius: 10px; border: 1.5px solid #1E6FFF; font-size: 14px; padding: 0; } QPushButton:hover { background-color: #DCE8FA; }";
    }
    return "QPushButton { background-color: transparent; color: #0B2A6B; font-weight: 500; border: none; border-radius: 10px; font-size: 14px; padding: 0; } QPushButton:hover { background-color: #EBF3FE; color: #1E6FFF; }";
}

void DatePickerPopup::updateDaysGrid() {
    QDate firstOfMonth(displayYear, displayMonth, 1);
    int firstCol = firstOfMonth.dayOfWeek() - 1;
    QDate startDate = firstOfMonth.addDays(-firstCol);
    QDate today = QDate::currentDate();

    for (int i = 0; i < 42; ++i) {
        QDate d = startDate.addDays(i);
        dayButtonDates[i] = d;
        QPushButton* btn = dayButtons[i];
        btn->setText(QString::number(d.day()));

        bool isCurrentMonth = (d.month() == displayMonth);
        bool isSelected = (d == selectedDate);
        bool isToday = (d == today);
        bool isSunday = (d.dayOfWeek() == 7);

        btn->setStyleSheet(getDayButtonStyle(isSelected, isCurrentMonth, isSunday, isToday));
    }
}

static QString periodButtonStyle(bool selected, bool current, const QString& padding) {
    if (selected) {
        return QString("QPushButton { background-color: #1A6BEB; color: #FFFFFF; font-weight: bold; "
                       "border-radius: 10px; border: none; font-size: 13px; padding: %1; }").arg(padding);
    }
    if (current) {
        return QString("QPushButton { background-color: #F0F6FF; color: #1A6BEB; font-weight: bold; "
                       "border: 1.5px solid #1A6BEB; border-radius: 10px; font-size: 13px; padding: %1; } "
                       "QPushButton:hover { background-color: #EBF3FE; }").arg(padding);
    }
    return QString("QPushButton { background-color: #FFFFFF; color: #102748; font-weight: 600; "
                   "border: 1px solid #D7E4F4; border-radius: 10px; font-size: 13px; padding: %1; } "
                   "QPushButton:hover { background-color: #E8F1FF; color: #1A6BEB; border-color: #1A6BEB; }").arg(padding);
}

void DatePickerPopup::updateMonthsGrid() {
    const QDate today = QDate::currentDate();
    for (int i = 0; i < 12; ++i) {
        const bool selected = displayYear == selectedDate.year() && i + 1 == selectedDate.month();
        const bool current = displayYear == today.year() && i + 1 == today.month();
        monthButtons[i]->setStyleSheet(periodButtonStyle(selected, current, "0 4px"));
    }
}

void DatePickerPopup::updateYearsGrid() {
    const int currentYear = QDate::currentDate().year();
    for (int i = 0; i < 12; ++i) {
        const int year = decadeStartYear + i;
        yearButtons[i]->setText(QString::number(year));
        yearButtons[i]->setStyleSheet(periodButtonStyle(year == selectedDate.year(), year == currentYear, "0"));
    }
}

void DatePickerPopup::navigate(int step) {
    if (currentMode == ViewMode::Days) {
        displayMonth += step;
        if (displayMonth < 1) { displayMonth = 12; --displayYear; }
        if (displayMonth > 12) { displayMonth = 1; ++displayYear; }
    } else if (currentMode == ViewMode::Months) {
        displayYear += step;
    } else {
        decadeStartYear += 12 * step;
    }
    setViewMode(currentMode);
}

void DatePickerPopup::onTitleClicked() {
    if (currentMode == ViewMode::Days) {
        setViewMode(ViewMode::Months);
    } else if (currentMode == ViewMode::Months) {
        setViewMode(ViewMode::Years);
    } else {
        setViewMode(ViewMode::Days);
    }
}

void DatePickerPopup::onTodayClicked() {
    QDate today = QDate::currentDate();
    selectedDate = today;
    displayMonth = today.month();
    displayYear = today.year();
    decadeStartYear = (today.year() / 12) * 12;

    setViewMode(ViewMode::Days);
}

void DatePickerPopup::handleDaysKeyNavigation(int key, Qt::KeyboardModifiers modifiers) {
    QDate newDate = selectedDate;
    switch (key) {
        case Qt::Key_Left:
            newDate = newDate.addDays(-1);
            break;
        case Qt::Key_Right:
            newDate = newDate.addDays(1);
            break;
        case Qt::Key_Up:
            newDate = newDate.addDays(-7);
            break;
        case Qt::Key_Down:
            newDate = newDate.addDays(7);
            break;
        case Qt::Key_PageUp:
            newDate = (modifiers & Qt::ControlModifier) ? newDate.addYears(-1) : newDate.addMonths(-1);
            break;
        case Qt::Key_PageDown:
            newDate = (modifiers & Qt::ControlModifier) ? newDate.addYears(1) : newDate.addMonths(1);
            break;
        default:
            return;
    }
    setSelectedDate(newDate);
}

void DatePickerPopup::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Escape) {
        reject();
        return;
    }
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
        accept();
        return;
    }

    if (currentMode == ViewMode::Days) {
        handleDaysKeyNavigation(event->key(), event->modifiers());
    } else {
        QDialog::keyPressEvent(event);
    }
}
