cmake_minimum_required(VERSION 3.21)

project(QtLibraryManagement LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Sql Network Test)

# 测试与演示共用的建表脚本（正式版本由 3 号的 db/schema.sql 提供）。
set(CATALOG_SCHEMA_FILE "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/schema_contract.sql")

add_library(catalog_core STATIC
    src/common/session.cpp
    src/catalog/book_service.cpp
    src/catalog/book_dialog.cpp
    src/catalog/admin_catalog_page.cpp
    src/catalog/admin_loan_page.cpp
)

target_include_directories(catalog_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(catalog_core PUBLIC Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Sql)

add_library(accounts_core STATIC
    src/common/session.cpp
    src/accounts/account_types.cpp
    src/accounts/auth_service.cpp
    src/accounts/in_memory_account_repository.cpp
    src/accounts/password_hasher.cpp
    src/accounts/reader_account_service.cpp
    src/accounts/sqlite_account_repository.cpp
    src/accounts/login_dialog.cpp
    src/accounts/reader_editor_dialog.cpp
    src/accounts/reader_management_page.cpp
    src/app/image_backdrop_widget.cpp
    src/app/library_brand_widget.cpp
)

target_include_directories(accounts_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(accounts_core
    PUBLIC Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Sql Qt6::Network
)

add_library(library_core STATIC
    src/app/library_database.cpp
    src/app/main_window.cpp
    src/app/reader_service_adapter.cpp
    src/circulation/circulation_service.cpp
    src/reader/booktablemodel.cpp
    src/reader/loantablemodel.cpp
    src/reader/myloanspage.cpp
    src/reader/searchbookpage.cpp
)
target_link_libraries(library_core PUBLIC accounts_core catalog_core)

add_executable(qt_library_management
    src/main.cpp
    resources.qrc
)
target_link_libraries(qt_library_management PRIVATE library_core)

enable_testing()

add_executable(tst_catalog tests/tst_catalog.cpp)
target_link_libraries(tst_catalog PRIVATE catalog_core Qt6::Test)
target_compile_definitions(tst_catalog PRIVATE CATALOG_SCHEMA_FILE="${CATALOG_SCHEMA_FILE}")
add_test(NAME catalog_service COMMAND tst_catalog)

add_executable(tst_catalog_ui tests/tst_catalog_ui.cpp)
target_link_libraries(tst_catalog_ui PRIVATE catalog_core Qt6::Test)
target_compile_definitions(tst_catalog_ui PRIVATE CATALOG_SCHEMA_FILE="${CATALOG_SCHEMA_FILE}")
add_test(NAME catalog_ui COMMAND tst_catalog_ui)

add_executable(tst_accounts tests/accounts/tst_accounts.cpp)
target_link_libraries(tst_accounts PRIVATE accounts_core Qt6::Test)
add_test(NAME accounts COMMAND tst_accounts)

add_executable(tst_library_integration tests/integration/tst_library_integration.cpp resources.qrc)
target_link_libraries(tst_library_integration PRIVATE library_core Qt6::Test)
add_test(NAME library_integration COMMAND tst_library_integration)

foreach(test_name catalog_service catalog_ui accounts library_integration)
    set_tests_properties(${test_name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endforeach()

add_executable(catalog_demo tests/demo_app/main.cpp)
target_link_libraries(catalog_demo PRIVATE catalog_core)
target_compile_definitions(catalog_demo PRIVATE CATALOG_SCHEMA_FILE="${CATALOG_SCHEMA_FILE}")
