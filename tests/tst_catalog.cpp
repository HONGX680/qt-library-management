#include "catalog/book_service.h"
#include "common/session.h"

#include <QDir>
#include <QFile>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QtTest>

#ifndef CATALOG_SCHEMA_FILE
#error "CATALOG_SCHEMA_FILE must point to db/schema.sql"
#endif

namespace {

bool execSql(QSqlDatabase db, const QString &sql)
{
    QSqlQuery query(db);
    const bool ok = query.exec(sql);
    if (!ok)
        qWarning() << "SQL failed:" << sql << query.lastError().text();
    return ok;
}

// 按分号切分 SQL 脚本，跳过注释，并保持 CREATE TRIGGER ... BEGIN ... END; 的完整性。
QStringList splitSqlStatements(const QString &script)
{
    QStringList statements;
    QString current;
    bool inTrigger = false;

    const QStringList lines = script.split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        const QString trimmed = line.trimmed();
        if (trimmed.isEmpty() || trimmed.startsWith(QLatin1String("--")))
            continue;

        current += line;
        current += QLatin1Char('\n');

        if (trimmed.startsWith(QLatin1String("CREATE TRIGGER"), Qt::CaseInsensitive)) {
            inTrigger = true;
        } else if (inTrigger && trimmed.compare(QLatin1String("END;"), Qt::CaseInsensitive) == 0) {
            inTrigger = false;
            statements << current.trimmed();
            current.clear();
        } else if (!inTrigger && trimmed.endsWith(QLatin1Char(';'))) {
            statements << current.trimmed();
            current.clear();
        }
    }

    if (!current.trimmed().isEmpty())
        statements << current.trimmed();
    return statements;
}

UserSession adminSession()
{
    UserSession session;
    session.userId = 1;
    session.role = UserRole::Admin;
    session.displayName = QStringLiteral("管理员");
    return session;
}

UserSession readerSession()
{
    UserSession session;
    session.userId = 2;
    session.role = UserRole::Reader;
    session.displayName = QStringLiteral("张同学");
    return session;
}

} // namespace

class TestCatalog : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    void addBookMakesItSearchable();
    void addBookRejectsDuplicateCodeIgnoringCase();
    void addBookRequiresAdmin();
    void addBookValidatesFields();
    void searchMatchesTitleAuthorAndCode();
    void searchEscapesLikeWildcards();
    void readerCannotSeeInactiveBooks();
    void adminCanListInactiveBooks();
    void editingProfileKeepsStock();
    void raisingTotalKeepsBorrowedCount();
    void totalBelowBorrowedIsRejected();
    void deactivateBlockedWhileLoanOpen();
    void deactivateAfterReturnKeepsHistory();
    void reactivateMakesBookVisibleAgain();
    void failedInsertRollsBack();
    void invalidSessionIsRejected();

private:
    QSqlDatabase openDatabase();
    int seedBook(const QString &code,
                 const QString &title,
                 const QString &author,
                 int total,
                 int available);
    bool seedLoan(int bookId, int readerId, const QString &borrowedAt, const QString &returnedAt);

    QString m_dbPath;
    QSqlDatabase m_db;
    int m_counter = 0;
};

void TestCatalog::initTestCase()
{
    QVERIFY2(QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE")),
             "缺少 QSQLITE 驱动，请检查 Qt 安装的 sqldrivers 插件");
}

void TestCatalog::init()
{
    // 数据库文件直接放在项目内的 .test-work 目录：沙箱环境会限制新建子目录的写入权限。
    const QString workBase = QDir::currentPath() + QStringLiteral("/.test-work");
    QVERIFY(QDir().mkpath(workBase));
    m_dbPath = QStringLiteral("%1/test_%2.db").arg(workBase).arg(++m_counter);

    m_db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),
                                     QStringLiteral("catalog_test_%1").arg(m_counter));
    m_db.setDatabaseName(m_dbPath);
    QVERIFY2(m_db.open(), qPrintable(m_db.lastError().text()));
    QVERIFY(execSql(m_db, QStringLiteral("PRAGMA foreign_keys = ON")));

    QFile schema(QStringLiteral(CATALOG_SCHEMA_FILE));
    QVERIFY2(schema.open(QIODevice::ReadOnly | QIODevice::Text), "无法打开建表脚本");

    const QStringList statements = splitSqlStatements(QString::fromUtf8(schema.readAll()));
    QVERIFY2(!statements.isEmpty(), "建表脚本为空");
    for (const QString &statement : statements)
        QVERIFY2(execSql(m_db, statement), qPrintable(statement));

    QVERIFY(execSql(m_db, QStringLiteral(
        "INSERT INTO users (id, username, display_name, password_hash, role, is_active) VALUES "
        "(1, 'admin', '管理员', 'x', 'admin', 1),"
        "(2, 'reader', '张同学', 'x', 'reader', 1),"
        "(3, 'reader2', '李同学', 'x', 'reader', 1)")));
}

void TestCatalog::cleanup()
{
    if (m_db.isOpen())
        m_db.close();
    m_db = QSqlDatabase();
    QSqlDatabase::removeDatabase(QStringLiteral("catalog_test_%1").arg(m_counter));
    QFile::remove(m_dbPath);
    QFile::remove(m_dbPath + QStringLiteral("-journal"));
    QFile::remove(m_dbPath + QStringLiteral("-wal"));
}

int TestCatalog::seedBook(const QString &code,
                          const QString &title,
                          const QString &author,
                          int total,
                          int available)
{
    QSqlQuery query(m_db);
    query.prepare(QStringLiteral("INSERT INTO books (code, title, author, total_count, available_count, is_active) "
                                 "VALUES (?, ?, ?, ?, ?, 1)"));
    query.addBindValue(code);
    query.addBindValue(title);
    query.addBindValue(author);
    query.addBindValue(total);
    query.addBindValue(available);
    if (!query.exec()) {
        qWarning() << query.lastError().text();
        return 0;
    }
    return query.lastInsertId().toInt();
}

bool TestCatalog::seedLoan(int bookId, int readerId, const QString &borrowedAt, const QString &returnedAt)
{
    QSqlQuery query(m_db);
    query.prepare(QStringLiteral("INSERT INTO loans (book_id, reader_id, borrowed_at, returned_at) "
                                 "VALUES (?, ?, ?, ?)"));
    query.addBindValue(bookId);
    query.addBindValue(readerId);
    query.addBindValue(borrowedAt);
    if (returnedAt.isEmpty())
        query.addBindValue(QVariant()); // 绑定 NULL，表示未归还
    else
        query.addBindValue(returnedAt);
    return query.exec();
}

void TestCatalog::addBookMakesItSearchable()
{
    CatalogService service(m_db);
    BookDraft draft;
    draft.code = QStringLiteral("B-1001");
    draft.title = QStringLiteral("数据结构与算法");
    draft.author = QStringLiteral("严蔚敏");
    draft.totalCount = 3;

    const BookResult added = service.addBook(adminSession(), draft);
    QVERIFY2(added.ok(), qPrintable(added.message));
    QCOMPARE(added.book.totalCount, 3);
    QCOMPARE(added.book.availableCount, 3);
    QVERIFY(added.book.isActive);

    const BookListResult found = service.searchBooks(readerSession(), QStringLiteral("数据"));
    QCOMPARE(found.books.size(), 1);
    QCOMPARE(found.books.first().code, QStringLiteral("B-1001"));

    const BookResult fetched = service.getBook(readerSession(), added.book.id);
    QVERIFY(fetched.ok());
    QCOMPARE(fetched.book.title, QStringLiteral("数据结构与算法"));
}

void TestCatalog::addBookRejectsDuplicateCodeIgnoringCase()
{
    CatalogService service(m_db);
    BookDraft first;
    first.code = QStringLiteral("B-2001");
    first.title = QStringLiteral("C++ Primer");
    first.author = QStringLiteral("Lippman");
    first.totalCount = 1;
    QVERIFY(service.addBook(adminSession(), first).ok());

    BookDraft second = first;
    second.code = QStringLiteral("b-2001");
    const BookResult duplicated = service.addBook(adminSession(), second);
    QVERIFY(!duplicated.ok());
    QCOMPARE(duplicated.error, BusinessError::DuplicateCode);
    QVERIFY(!duplicated.message.isEmpty());

    const BookListResult all = service.searchBooks(adminSession(), QString());
    QCOMPARE(all.books.size(), 1);
}

void TestCatalog::addBookRequiresAdmin()
{
    CatalogService service(m_db);
    BookDraft draft;
    draft.code = QStringLiteral("B-3001");
    draft.title = QStringLiteral("越权测试");
    draft.author = QStringLiteral("匿名");
    draft.totalCount = 1;

    const BookResult denied = service.addBook(readerSession(), draft);
    QCOMPARE(denied.error, BusinessError::PermissionDenied);

    UserSession anonymous;
    QCOMPARE(service.addBook(anonymous, draft).error, BusinessError::NotAuthenticated);
    QVERIFY(service.searchBooks(anonymous, QString()).error == BusinessError::NotAuthenticated);
}

void TestCatalog::addBookValidatesFields()
{
    CatalogService service(m_db);
    BookDraft draft;
    draft.code = QStringLiteral("B-4001");
    draft.title = QStringLiteral("   ");
    draft.author = QStringLiteral("某人");
    draft.totalCount = 1;
    QCOMPARE(service.addBook(adminSession(), draft).error, BusinessError::InvalidArgument);

    draft.title = QStringLiteral("合法书名");
    draft.totalCount = 0;
    QCOMPARE(service.addBook(adminSession(), draft).error, BusinessError::InvalidArgument);

    draft.totalCount = 2;
    draft.code = QString();
    QCOMPARE(service.addBook(adminSession(), draft).error, BusinessError::InvalidArgument);

    QCOMPARE(service.searchBooks(adminSession(), QString()).books.size(), 0);
}

void TestCatalog::searchMatchesTitleAuthorAndCode()
{
    CatalogService service(m_db);
    seedBook(QStringLiteral("B-5001"), QStringLiteral("算法导论"), QStringLiteral("Cormen"), 2, 2);
    seedBook(QStringLiteral("B-5002"), QStringLiteral("深入理解计算机系统"), QStringLiteral("Bryant"), 1, 1);

    QCOMPARE(service.searchBooks(readerSession(), QStringLiteral("算法")).books.size(), 1);
    QCOMPARE(service.searchBooks(readerSession(), QStringLiteral("Bryant")).books.size(), 1);
    QCOMPARE(service.searchBooks(readerSession(), QStringLiteral("b-5002")).books.size(), 1);
    QCOMPARE(service.searchBooks(readerSession(), QStringLiteral("不存在的书")).books.size(), 0);

    const BookListResult all = service.searchBooks(readerSession(), QStringLiteral("  "));
    QCOMPARE(all.books.size(), 2);

    QStringList codes;
    for (const BookRecord &book : all.books)
        codes << book.code;
    codes.sort();
    QCOMPARE(codes, QStringList({QStringLiteral("B-5001"), QStringLiteral("B-5002")}));
}

void TestCatalog::searchEscapesLikeWildcards()
{
    CatalogService service(m_db);
    seedBook(QStringLiteral("B-6001"), QStringLiteral("100%纯棉"), QStringLiteral("厂商"), 1, 1);
    seedBook(QStringLiteral("B-6002"), QStringLiteral("C_Primer"), QStringLiteral("Lippman"), 1, 1);

    QCOMPARE(service.searchBooks(readerSession(), QStringLiteral("100%")).books.size(), 1);
    QCOMPARE(service.searchBooks(readerSession(), QStringLiteral("%")).books.size(), 1);
    QCOMPARE(service.searchBooks(readerSession(), QStringLiteral("C_")).books.size(), 1);
    QCOMPARE(service.searchBooks(readerSession(), QStringLiteral("100_")).books.size(), 0);
}

void TestCatalog::readerCannotSeeInactiveBooks()
{
    CatalogService service(m_db);
    const int bookId = seedBook(QStringLiteral("B-7001"), QStringLiteral("已下架的书"),
                                QStringLiteral("作者"), 1, 1);
    QVERIFY(service.setBookActive(adminSession(), bookId, false).ok());

    QCOMPARE(service.searchBooks(readerSession(), QString()).books.size(), 0);
    QCOMPARE(service.searchBooks(readerSession(), QStringLiteral("已下架"), true).books.size(), 0);
    QCOMPARE(service.getBook(readerSession(), bookId).error, BusinessError::NotFound);
}

void TestCatalog::adminCanListInactiveBooks()
{
    CatalogService service(m_db);
    const int bookId = seedBook(QStringLiteral("B-8001"), QStringLiteral("待下架"),
                                QStringLiteral("作者"), 1, 1);
    QVERIFY(service.setBookActive(adminSession(), bookId, false).ok());

    const BookListResult visible = service.searchBooks(adminSession(), QString());
    QCOMPARE(visible.books.size(), 0);

    const BookListResult all = service.searchBooks(adminSession(), QString(), true);
    QCOMPARE(all.books.size(), 1);
    QCOMPARE(all.books.first().isActive, false);

    const BookResult fetched = service.getBook(adminSession(), bookId);
    QVERIFY(fetched.ok());
    QVERIFY(!fetched.book.isActive);
}

void TestCatalog::editingProfileKeepsStock()
{
    CatalogService service(m_db);
    const int bookId = seedBook(QStringLiteral("B-9001"), QStringLiteral("旧书名"),
                                QStringLiteral("旧作者"), 5, 3);

    BookDraft draft;
    draft.code = QStringLiteral("B-9001");
    draft.title = QStringLiteral("新书名");
    draft.author = QStringLiteral("新作者");
    draft.totalCount = 5;

    const BookResult updated = service.updateBook(adminSession(), bookId, draft);
    QVERIFY2(updated.ok(), qPrintable(updated.message));
    QCOMPARE(updated.book.title, QStringLiteral("新书名"));
    QCOMPARE(updated.book.totalCount, 5);
    QCOMPARE(updated.book.availableCount, 3);
    QCOMPARE(updated.book.borrowedCount(), 2);
}

void TestCatalog::raisingTotalKeepsBorrowedCount()
{
    CatalogService service(m_db);
    const int bookId = seedBook(QStringLiteral("B-9101"), QStringLiteral("库存测试"),
                                QStringLiteral("作者"), 2, 1);
    QVERIFY(seedLoan(bookId, 2, QStringLiteral("2026-03-01T09:00:00Z"), QString()));

    const BookResult result = service.setTotalCount(adminSession(), bookId, 5);
    QVERIFY2(result.ok(), qPrintable(result.message));
    QCOMPARE(result.book.totalCount, 5);
    QCOMPARE(result.book.availableCount, 4);
    QCOMPARE(result.book.borrowedCount(), 1);

    const BookResult shrunk = service.setTotalCount(adminSession(), bookId, 1);
    QVERIFY2(shrunk.ok(), qPrintable(shrunk.message));
    QCOMPARE(shrunk.book.totalCount, 1);
    QCOMPARE(shrunk.book.availableCount, 0);
}

void TestCatalog::totalBelowBorrowedIsRejected()
{
    CatalogService service(m_db);
    const int bookId = seedBook(QStringLiteral("B-9201"), QStringLiteral("已借光"),
                                QStringLiteral("作者"), 1, 0);
    QVERIFY(seedLoan(bookId, 2, QStringLiteral("2026-03-02T10:00:00Z"), QString()));

    const BookResult result = service.setTotalCount(adminSession(), bookId, 0);
    QCOMPARE(result.error, BusinessError::StockBelowBorrowed);
    QVERIFY(!result.message.isEmpty());

    const BookResult unchanged = service.getBook(adminSession(), bookId);
    QCOMPARE(unchanged.book.totalCount, 1);
    QCOMPARE(unchanged.book.availableCount, 0);
}

void TestCatalog::deactivateBlockedWhileLoanOpen()
{
    CatalogService service(m_db);
    const int bookId = seedBook(QStringLiteral("B-9301"), QStringLiteral("借出中"),
                                QStringLiteral("作者"), 1, 0);
    QVERIFY(seedLoan(bookId, 2, QStringLiteral("2026-03-03T11:00:00Z"), QString()));

    const OperationResult result = service.setBookActive(adminSession(), bookId, false);
    QCOMPARE(result.error, BusinessError::HasActiveLoans);

    const BookListResult stillThere = service.searchBooks(readerSession(), QString());
    QCOMPARE(stillThere.books.size(), 1);
}

void TestCatalog::deactivateAfterReturnKeepsHistory()
{
    CatalogService service(m_db);
    const int bookId = seedBook(QStringLiteral("B-9401"), QStringLiteral("已归还"),
                                QStringLiteral("作者"), 1, 1);
    QVERIFY(seedLoan(bookId, 2, QStringLiteral("2026-03-04T08:00:00Z"),
                     QStringLiteral("2026-03-06T08:00:00Z")));

    QVERIFY(service.setBookActive(adminSession(), bookId, false).ok());
    QCOMPARE(service.searchBooks(readerSession(), QString()).books.size(), 0);

    QSqlQuery history(m_db);
    QVERIFY(history.exec(QStringLiteral("SELECT COUNT(*) FROM loans WHERE book_id = %1").arg(bookId)));
    QVERIFY(history.next());
    QCOMPARE(history.value(0).toInt(), 1);

    const BookResult archived = service.getBook(adminSession(), bookId);
    QVERIFY(archived.ok());
    QVERIFY(!archived.book.isActive);
}

void TestCatalog::reactivateMakesBookVisibleAgain()
{
    CatalogService service(m_db);
    const int bookId = seedBook(QStringLiteral("B-9501"), QStringLiteral("重新上架"),
                                QStringLiteral("作者"), 2, 2);
    QVERIFY(service.setBookActive(adminSession(), bookId, false).ok());
    QCOMPARE(service.searchBooks(readerSession(), QString()).books.size(), 0);

    QVERIFY(service.setBookActive(adminSession(), bookId, true).ok());
    QCOMPARE(service.searchBooks(readerSession(), QString()).books.size(), 1);
}

void TestCatalog::failedInsertRollsBack()
{
    CatalogService service(m_db);
    QVERIFY(execSql(m_db, QStringLiteral(
        "CREATE TRIGGER fail_books BEFORE INSERT ON books "
        "BEGIN SELECT RAISE(ABORT, 'injected failure'); END")));

    BookDraft draft;
    draft.code = QStringLiteral("B-9601");
    draft.title = QStringLiteral("触发器拦截");
    draft.author = QStringLiteral("作者");
    draft.totalCount = 1;

    const BookResult result = service.addBook(adminSession(), draft);
    QCOMPARE(result.error, BusinessError::DatabaseError);

    QCOMPARE(service.searchBooks(adminSession(), QString()).books.size(), 0);

    QVERIFY(execSql(m_db, QStringLiteral("DROP TRIGGER fail_books")));
}

void TestCatalog::invalidSessionIsRejected()
{
    CatalogService service(m_db);
    UserSession session;
    session.userId = 2; // 有 id 但没有角色
    QCOMPARE(service.searchBooks(session, QString()).error, BusinessError::NotAuthenticated);
    QCOMPARE(service.setTotalCount(session, 1, 2).error, BusinessError::NotAuthenticated);
    QCOMPARE(service.setBookActive(session, 1, false).error, BusinessError::NotAuthenticated);
}

QTEST_GUILESS_MAIN(TestCatalog)
#include "tst_catalog.moc"

