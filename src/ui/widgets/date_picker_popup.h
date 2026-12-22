#pragma once

#include <QDialog>
#include <QDate>
#include <QPushButton>
#include <QStackedWidget>

// Hộp thoại popup chọn ngày đầy đủ (Ngày - Tháng - Năm) và chọn Tháng/Năm
class DatePickerPopup : public QDialog {
    Q_OBJECT

public:
    enum class ViewMode {
        Days = 0,
        Months = 1,
        Years = 2
    };

    explicit DatePickerPopup(const QDate& initialDate = QDate::currentDate(), QWidget* parent = nullptr);
    ~DatePickerPopup() override = default;

    QDate getSelectedDate() const { return selectedDate; }

    static bool selectMonthYear(QWidget* parent, int& inOutMonth, int& inOutYear, const QString& title = "Chọn tháng và năm");

protected:
    void keyPressEvent(QKeyEvent* event) override;

private slots:
    void navigate(int step);
    void onTitleClicked();
    void onTodayClicked();
    void onDayButtonClicked(int idx);
    void onMonthButtonClicked(int monthNum);
    void onYearButtonClicked(int year);

private:
    void setupUi();
    void setupHeaderRow(class QVBoxLayout* mainLayout);
    void setupFooterRow(class QVBoxLayout* mainLayout);
    void setupDaysView();
    void setupWeekdayHeader(class QVBoxLayout* layout);
    void setupMonthYearView(ViewMode mode);
    void setSelectedDate(const QDate& date);
    void handleDaysKeyNavigation(int key, Qt::KeyboardModifiers modifiers);

    void updateHeader();
    void updateDaysGrid();
    void updateMonthsGrid();
    void updateYearsGrid();
    static QString getDayButtonStyle(bool isSelected, bool isCurrentMonth, bool isSunday, bool isToday);

    void setViewMode(ViewMode mode);
    static QIcon makeChevronIcon(bool left);

    QDate selectedDate;
    int displayMonth;
    int displayYear;
    int decadeStartYear;
    ViewMode currentMode;

    QPushButton* btnTitle = nullptr;
    QStackedWidget* stackViews = nullptr;
    QWidget* pageDays = nullptr;

    QPushButton* dayButtons[42]{};
    QDate dayButtonDates[42]{};
    QPushButton* monthButtons[12]{};
    QPushButton* yearButtons[12]{};
};
