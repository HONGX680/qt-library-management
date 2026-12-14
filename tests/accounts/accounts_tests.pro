QT += core network sql testlib

CONFIG += c++17 console testcase
CONFIG -= app_bundle

TEMPLATE = app
TARGET = tst_accounts

INCLUDEPATH += ../../src

HEADERS += \
    ../../src/accounts/account_repository.h \
    ../../src/accounts/account_types.h \
    ../../src/accounts/auth_service.h \
    ../../src/accounts/in_memory_account_repository.h \
    ../../src/accounts/password_hasher.h \
    ../../src/accounts/reader_account_service.h \
    ../../src/accounts/sqlite_account_repository.h

SOURCES += \
    tst_accounts.cpp \
    ../../src/accounts/account_types.cpp \
    ../../src/accounts/auth_service.cpp \
    ../../src/accounts/in_memory_account_repository.cpp \
    ../../src/accounts/password_hasher.cpp \
    ../../src/accounts/reader_account_service.cpp \
    ../../src/accounts/sqlite_account_repository.cpp
