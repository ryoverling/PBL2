cmake_minimum_required(VERSION 3.16)

project(MoneyManager VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    add_compile_options(/utf-8)
endif()

# Thu vien C++ thuan, khong phu thuoc Qt
add_library(core STATIC
    src/core/utils.cpp
    src/core/model/user.cpp
    src/core/model/wallet.cpp
    src/core/model/category.cpp
    src/core/model/transaction.cpp
    src/core/file_storage.cpp
    src/core/manager/wallet_manager.cpp
    src/core/manager/category_manager.cpp
    src/core/manager/transaction_manager.cpp
    src/core/manager/user_manager.cpp
    src/core/manager/money_manager.cpp
)

target_include_directories(core PUBLIC src/core)

# Co the build rieng core tren may chua cai Qt.
find_package(Qt6 COMPONENTS Widgets QUIET)
if(Qt6_FOUND)
    set(CMAKE_AUTOMOC ON)
    set(CMAKE_AUTOUIC ON)
    set(CMAKE_AUTORCC ON)

    file(GLOB_RECURSE UI_SOURCES CONFIGURE_DEPENDS
        "src/ui/*.cpp"
        "src/ui/*.h"
        "src/ui/*.ui"
        "src/ui/*.qrc"
    )

    add_executable(MoneyManager WIN32 ${UI_SOURCES})
    target_link_libraries(MoneyManager PRIVATE core Qt6::Widgets)
    if(WIN32)
        target_link_libraries(MoneyManager PRIVATE dwmapi)
    endif()
    target_include_directories(MoneyManager PRIVATE src/ui)
    target_compile_definitions(MoneyManager PRIVATE DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
endif()
