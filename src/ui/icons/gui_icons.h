#pragma once

#include <QColor>
#include <QIcon>
#include <QPixmap>
#include <QString>
#include "model/wallet.h"

namespace GuiIcons {

// App Logo & 5 Nav Header Icons
QIcon createAppLogoIcon(int size = 36);
QIcon createHomeNavIcon(const QColor& color = QColor("#5B6B8C"));
QIcon createExchangeNavIcon(const QColor& color = QColor("#5B6B8C"));
QIcon createWalletNavIcon(const QColor& color = QColor("#5B6B8C"));
QIcon createStatsNavIcon(const QColor& color = QColor("#5B6B8C"));
QIcon createSettingsNavIcon(const QColor& color = QColor("#5B6B8C"));

// Icon cho Form Đăng nhập & Đăng ký
QIcon createUserIcon(const QColor& color = QColor("#5B6B8C"));
QIcon createLockIcon(const QColor& color = QColor("#5B6B8C"));
QIcon createRightArrowIcon(const QColor& color = Qt::white);
QIcon createKeyIcon(const QColor& color = QColor("#1E6FFF"));

// Icon cho các Nút thao tác
QIcon createPlusIcon(const QColor& color = Qt::white);
QIcon createEditIcon(const QColor& color = QColor("#1E6FFF"));
QIcon createTrashIcon(const QColor& color = QColor("#E0173D"));
QIcon createListIcon(int size = 16, const QColor& color = QColor("#1E6FFF"));
QIcon createCalendarIcon(const QColor& color = QColor("#1E6FFF"));
QIcon createFilterIcon(const QColor& color = QColor("#5B6B8C"));
QIcon createWalletIcon(const QColor& color = QColor("#5B6B8C"));
QIcon createTagIcon(const QColor& color = QColor("#5B6B8C"));
QIcon createArrowUpIcon(const QColor& color = QColor("#0E8F4F"));
QIcon createArrowDownIcon(const QColor& color = QColor("#E0173D"));

// Nút reset, logout, mắt, khóa
QPixmap createResetIcon(int size = 16, const QColor& color = QColor("#1E6FFF"));
QPixmap createLogoutIcon(int size = 16, const QColor& color = QColor("#E0173D"));
QPixmap createLockActionIcon(int size = 16, const QColor& color = Qt::white);
QPixmap createEyeActionIcon(bool slash = false, int size = 18, const QColor& color = QColor("#5B6B8C"));

// Sparkline & Mini Chart
QPixmap createSparkline(bool up, int width = 56, int height = 26);
QPixmap createWaveSparkline(bool income, int width = 80, int height = 36);
QPixmap createMiniBars(int width = 80, int height = 36, const QColor& color = QColor("#1E6FFF"));

// Badge vuông bo góc cho KPI & Hộp thoại
QPixmap createKpiBadge(const QString& kind, int size = 44);
QPixmap createScaleBadge(int size = 44);
QPixmap createCalendarBadge(int size = 44);
QPixmap createExchangeBadge(int size = 44);
QPixmap createPlanBadge(const QString& type, int size = 24);

// Icon tròn nền màu cho bảng giao dịch
QIcon createCategoryCircleIcon(const QString& categoryName, int size = 28);

// Icon nhỏ cho Header cột bảng giao dịch
QIcon createSortHeaderIcon();
QIcon createCoinHeaderIcon();
QIcon createCalendarHeaderIcon();
QIcon createWalletHeaderIcon();
QIcon createTagHeaderIcon();
QIcon createNoteHeaderIcon();

// Hình minh họa ví tiền & đăng nhập
QPixmap createHeroWalletIllustration(int width = 130, int height = 95);
QPixmap createLoginIllustration(int width = 200, int height = 120);

// Thẻ ví & header trang Ví
QPixmap createWalletCardIcon(const QString& kind, int size = 42);
QPixmap createWalletBadgeIcon(const QString& walletName, WalletType type, int size = 26);
QPixmap createChevronCircle(int size = 32);
QPixmap createWalletPageHeaderIcon(int size = 44);

// Header trang Thống kê
QPixmap createStatisticsHeaderIcon(int size = 44);

} // namespace GuiIcons
