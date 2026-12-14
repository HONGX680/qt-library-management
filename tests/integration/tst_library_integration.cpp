#include "accounts/auth_service.h"
#include "accounts/password_hasher.h"
#include "accounts/reader_account_service.h"
#include "accounts/sqlite_account_repository.h"
#include "app/library_database.h"
#include "app/main_window.h"
#include "catalog/admin_catalog_page.h"
#include "catalog/admin_loan_page.h"
#include "catalog/book_service.h"
#include "circulation/circulation_service.h"
#include "reader/myloanspage.h"
#include "reader/searchbookpage.h"

#include <QPushButton>
#include <QSqlQuery>
#include <QStackedWidget>
#include <QTabBar>
#include <QTableView>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QtTest>

namespace {
QPushButton *buttonWithText(const QWidget &widget, const QString &text)
{
    for (auto *button : widget.findChildren<QPushButton *>()) {
        if (button->text() == text)
            return button;
    }
    return nullptr;
}

int loanRowForBook(const QAbstractItemModel &model, const QString &bookCode)
{
    for (int row = 0; row < model.rowCount(); ++row) {
        if (model.index(row, LoanTableModel::ColCode).data().toString() == bookCode)
            return row;
    }
    return -1;
}

QString adminLoanStatus(const QTableWidget &table, const QString &bookCode,
                        const QString &readerName)
{
    for (int row = 0; row < table.rowCount(); ++row) {
        if (table.item(row, 1)->text() == bookCode && table.item(row, 3)->text() == readerName)
            return table.item(row, 6)->text();
    }
    return {};
}
} // namespace

class TestLibraryIntegration : public QObject
{
    Q_OBJECT

private slots:
    void readerBorrowReturnAndAdminView();
};

void TestLibraryIntegration::readerBorrowReturnAndAdminView()
{
    const QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString databasePath = directory.filePath(QStringLiteral("library.sqlite"));
    const PasswordHasher hasher(1000);
    LibraryDatabase storage;
    QString error;
    QVERIFY2(storage.open(databasePath, &error), qPrintable(error));
    QVERIFY2(storage.seedDemo(hasher, &error), qPrintable(error));

    const auto database = storage.database();
    SqliteAccountRepository accounts(database);
    AuthService auth(accounts, hasher);
    CatalogService catalog(database);
    CirculationService circulation(database);
    ReaderAccountService readerAccounts(accounts, hasher, [&circulation](int readerId) {
        return circulation.hasOutstandingLoans(readerId);
    });

    const auto admin = auth.login(QStringLiteral("demo-admin"), QStringLiteral("Admin123"));
    QVERIFY2(admin.ok, qPrintable(admin.message));
    QVERIFY(admin.session.isAdmin());
    const auto reader = auth.login(QStringLiteral("demo-reader-b"), QStringLiteral("Reader123"));
    QVERIFY2(reader.ok, qPrintable(reader.message));
    QVERIFY(reader.session.isReader());

    MainWindow adminWindow(admin.session, readerAccounts, catalog, circulation);
    QVERIFY(adminWindow.findChild<QWidget *>(QStringLiteral("ReaderManagementPage")));
    QVERIFY(adminWindow.findChild<AdminCatalogPage *>());
    QVERIFY(!adminWindow.findChild<SearchBookPage *>());
    auto *adminTabs = adminWindow.findChild<QTabBar *>(QStringLiteral("ServiceTabs"));
    auto *adminPages = adminWindow.findChild<QStackedWidget *>(QStringLiteral("PageStack"));
    auto *allLoans = adminWindow.findChild<QTableWidget *>(QStringLiteral("loanTable"));
    QVERIFY(adminTabs && adminPages && allLoans);
    QCOMPARE(adminTabs->count(), 3);
    adminTabs->setCurrentIndex(2);
    QCOMPARE(adminPages->currentIndex(), 2);
    QCOMPARE(allLoans->rowCount(), 3);

    MainWindow readerWindow(reader.session, readerAccounts, catalog, circulation);
    QVERIFY(!readerWindow.findChild<QWidget *>(QStringLiteral("ReaderManagementPage")));
    QVERIFY(!readerWindow.findChild<AdminLoanPage *>());
    auto *searchPage = readerWindow.findChild<SearchBookPage *>();
    auto *loansPage = readerWindow.findChild<MyLoansPage *>();
    auto *readerTabs = readerWindow.findChild<QTabBar *>(QStringLiteral("ServiceTabs"));
    auto *readerPages = readerWindow.findChild<QStackedWidget *>(QStringLiteral("PageStack"));
    QVERIFY(searchPage && loansPage && readerTabs && readerPages);
    QCOMPARE(readerTabs->count(), 2);
    auto *books = searchPage->findChild<QTableView *>();
    auto *myLoans = loansPage->findChild<QTableView *>();
    auto *borrow = buttonWithText(*searchPage, QStringLiteral("借阅选中图书"));
    auto *returnBook = buttonWithText(*loansPage, QStringLiteral("归还选中记录"));
    QVERIFY(books && myLoans && borrow && returnBook);
    QVERIFY(books->model() && myLoans->model());

    QCOMPARE(myLoans->model()->rowCount(), 1);
    QCOMPARE(loanRowForBook(*myLoans->model(), QStringLiteral("DEMO-002")), 0);
    const QString bookCode = QStringLiteral("DEMO-001");
    searchPage->search(bookCode);
    QCOMPARE(books->model()->rowCount(), 1);
    QCOMPARE(books->model()->index(0, BookTableModel::ColAvailable).data().toInt(), 1);
    books->selectRow(0);
    QVERIFY(borrow->isEnabled());
    borrow->click();
    QCOMPARE(books->model()->index(0, BookTableModel::ColAvailable).data().toInt(), 0);
    QCOMPARE(myLoans->model()->rowCount(), 2);

    readerTabs->setCurrentIndex(1);
    QCOMPARE(readerPages->currentIndex(), 1);
    int loanRow = loanRowForBook(*myLoans->model(), bookCode);
    QVERIFY(loanRow >= 0);
    QCOMPARE(myLoans->model()->index(loanRow, LoanTableModel::ColStatus).data().toString(),
             QStringLiteral("未归还"));
    adminTabs->setCurrentIndex(1);
    adminTabs->setCurrentIndex(2);
    QCOMPARE(allLoans->rowCount(), 4);
    QCOMPARE(adminLoanStatus(*allLoans, bookCode, reader.session.displayName), QStringLiteral("未归还"));

    myLoans->selectRow(loanRow);
    QVERIFY(returnBook->isEnabled());
    returnBook->click();
    loanRow = loanRowForBook(*myLoans->model(), bookCode);
    QVERIFY(loanRow >= 0);
    QVERIFY(myLoans->model()->index(loanRow, LoanTableModel::ColStatus).data().toString()
                .startsWith(QStringLiteral("已归还")));
    QCOMPARE(books->model()->index(0, BookTableModel::ColAvailable).data().toInt(), 1);
    adminTabs->setCurrentIndex(1);
    adminTabs->setCurrentIndex(2);
    QCOMPARE(adminLoanStatus(*allLoans, bookCode, reader.session.displayName), QStringLiteral("已归还"));

    LibraryDatabase reopened;
    QVERIFY2(reopened.open(databasePath, &error), qPrintable(error));
    QSqlQuery persisted(reopened.database());
    QVERIFY(persisted.prepare(QStringLiteral(
        "SELECT books.available_count, loans.returned_at FROM loans "
        "JOIN books ON books.id = loans.book_id WHERE books.code = ? AND loans.reader_id = ?")));
    persisted.addBindValue(bookCode);
    persisted.addBindValue(reader.session.userId);
    QVERIFY(persisted.exec());
    QVERIFY(persisted.next());
    QCOMPARE(persisted.value(0).toInt(), 1);
    QVERIFY(!persisted.value(1).toString().isEmpty());
    QVERIFY(!persisted.next());
}

QTEST_MAIN(TestLibraryIntegration)
#include "tst_library_integration.moc"
