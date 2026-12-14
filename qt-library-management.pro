QT += core gui widgets network sql

CONFIG += c++17 warn_on
CONFIG -= app_bundle

TEMPLATE = app
TARGET = qt-library-management

INCLUDEPATH += src
RESOURCES += resources.qrc

HEADERS += \
    src/accounts/account_repository.h \
    src/accounts/account_types.h \
    src/accounts/auth_service.h \
    src/accounts/in_memory_account_repository.h \
    src/accounts/login_dialog.h \
    src/accounts/password_hasher.h \
    src/accounts/reader_account_service.h \
    src/accounts/reader_editor_dialog.h \
    src/accounts/reader_management_page.h \
    src/accounts/sqlite_account_repository.h \
    src/app/image_backdrop_widget.h \
    src/app/library_brand_widget.h \
    src/app/main_window.h

SOURCES += \
    src/main.cpp \
    src/accounts/account_types.cpp \
    src/accounts/auth_service.cpp \
    src/accounts/in_memory_account_repository.cpp \
    src/accounts/login_dialog.cpp \
    src/accounts/password_hasher.cpp \
    src/accounts/reader_account_service.cpp \
    src/accounts/reader_editor_dialog.cpp \
    src/accounts/reader_management_page.cpp \
    src/accounts/sqlite_account_repository.cpp \
    src/app/image_backdrop_widget.cpp \
    src/app/library_brand_widget.cpp \
    src/app/main_window.cpp
