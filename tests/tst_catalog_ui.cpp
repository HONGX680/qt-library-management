#include "catalog/admin_catalog_page.h"
#include "catalog/admin_loan_page.h"
#include "catalog/book_service.h"
#include "common/session.h"

#include <QCheckBox>
#include <QDir>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTableWidget>
#include <QtTest>

#ifndef CATALOG_SCHEMA_FILE
#error "CATALOG_SCHEMA_FILE must point to db/schema.sql"
#endif

namespace {

// 按分号切分建表脚本，跳过注释，并保持 CREATE TRIGGER ... BEGIN ... END; 的完整性。
QStringList splitSqlStatements(const QString &script)
{
    QStringList statements;
    QString current;
    bool inTrigger = false;
    for (const QString &line : script.split(QLatin1Char('\n'))) {
        const QString trimmed = line.trimmed();
        if (trimmed.isEmpty() || trimmed.startsWith(QLatin1String("--")))
            continue;
        current += line + QLatin1Char('\n');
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

bool applySchema(QSqlDatabase db)
{
    QFile schema(QStringLiteral(CATALOG_SCHEMA_FILE));
    if (!schema.open(QIODevice::ReadOnly | QIODevice::Text))
        return false;

    const QStringList statements = splitSqlStatements(QString::fromUtf8(schema.readAll()));
    for (const QString &statement : statements) {
        QSqlQuery query(db);
        if (!query.exec(statement))
            return false;
    }
    return true;
}

class FakeLoanQuery : public ILoanQuery {
public:
    LoanListResult result;

    LoanListResult listLoans(const UserSession &) override { return result; }
};

// 表格按书名排序，测试按编号定位行，避免依赖中文排序结果。
int rowOfCode(QTableWidget *table, const QString &code)
{
    for (int row = 0; row < table->rowCount(); ++row) {
        if (table->item(row, 0) && table->item(row, 0)->text() == code)
            return row;
    }
    return -1;
}

} // namespace

class TestCatalogUi : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void pageListsBooksWithStock();
    void searchFiltersRows();
    void inactiveBooksHiddenUntilToggled();
    void selectionDrivesButtons();
    void loanPageRendersRecords();
    void loanPageShowsFailureMessage();
    void statsLabelReflectsFilters();
    void thousandCopyDatasetShows68Kinds1000Copies();
    void longTextExposesFullContentInTooltip();
    void loanPageExposesFullContentInTooltip();

private:
    QSqlDatabase openDatabase();

    QString m_dbPath;
    QSqlDatabase m_db;
    int m_counter = 0;
};

void TestCatalogUi::init()
{
    // 数据库文件直接放在项目内的 .test-work 目录：沙箱环境会限制新建子目录的写入权限。
    const QString workBase = QDir::currentPath() + QStringLiteral("/.test-work");
    QVERIFY(QDir().mkpath(workBase));

    m_db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),
                                     QStringLiteral("catalog_ui_%1").arg(++m_counter));
    m_dbPath = QStringLiteral("%1/ui_%2.db").arg(workBase).arg(m_counter);
    m_db.setDatabaseName(m_dbPath);
    QVERIFY2(m_db.open(), qPrintable(m_db.lastError().text()));
    QVERIFY(applySchema(m_db));

    QSqlQuery seed(m_db);
    QVERIFY(seed.exec(QStringLiteral(
        "INSERT INTO users (id, username, display_name, password_hash, role, is_active) VALUES "
        "(1, 'admin', '管理员', 'x', 'admin', 1), (2, 'reader', '张同学', 'x', 'reader', 1)")));
    QVERIFY(seed.exec(QStringLiteral(
        "INSERT INTO books (code, title, author, total_count, available_count, is_active) VALUES "
        "('B-1001', '算法导论', 'Cormen', 3, 2, 1),"
        "('B-1002', '深入理解计算机系统', 'Bryant', 1, 0, 1),"
        "('B-1003', '已下架书目', '匿名', 2, 2, 0)")));
    QVERIFY(seed.exec(QStringLiteral(
        "INSERT INTO loans (book_id, reader_id, borrowed_at, returned_at) VALUES "
        "(1, 2, '2026-03-01T09:30:00Z', '2026-03-05T10:00:00Z'),"
        "(2, 2, '2026-03-06T14:10:00Z', NULL)")));
}

void TestCatalogUi::cleanup()
{
    if (m_db.isOpen())
        m_db.close();
    const QString name = QStringLiteral("catalog_ui_%1").arg(m_counter);
    m_db = QSqlDatabase();
    QSqlDatabase::removeDatabase(name);
    QFile::remove(m_dbPath);
    QFile::remove(m_dbPath + QStringLiteral("-journal"));
    QFile::remove(m_dbPath + QStringLiteral("-wal"));
}

void TestCatalogUi::pageListsBooksWithStock()
{
    CatalogService service(m_db);
    UserSession admin;
    admin.userId = 1;
    admin.role = UserRole::Admin;

    AdminCatalogPage page(&service, admin);
    auto *table = page.findChild<QTableWidget *>(QStringLiteral("bookTable"));
    QVERIFY(table);

    QCOMPARE(table->rowCount(), 2); // 默认只显示在架图书
    QCOMPARE(table->columnCount(), 7);

    const int row = rowOfCode(table, QStringLiteral("B-1001"));
    QVERIFY(row >= 0);
    QCOMPARE(table->item(row, 1)->text(), QStringLiteral("算法导论"));
    QCOMPARE(table->item(row, 3)->text(), QStringLiteral("3"));
    QCOMPARE(table->item(row, 4)->text(), QStringLiteral("2"));
    QCOMPARE(table->item(row, 5)->text(), QStringLiteral("1"));
    QCOMPARE(table->item(row, 6)->text(), QStringLiteral("在架"));

    const int borrowedAllRow = rowOfCode(table, QStringLiteral("B-1002"));
    QVERIFY(borrowedAllRow >= 0);
    QCOMPARE(table->item(borrowedAllRow, 4)->text(), QStringLiteral("0"));
}

void TestCatalogUi::searchFiltersRows()
{
    CatalogService service(m_db);
    UserSession admin;
    admin.userId = 1;
    admin.role = UserRole::Admin;

    AdminCatalogPage page(&service, admin);
    auto *table = page.findChild<QTableWidget *>(QStringLiteral("bookTable"));
    auto *edit = page.findChild<QLineEdit *>(QStringLiteral("searchEdit"));
    auto *button = page.findChild<QPushButton *>(QStringLiteral("searchButton"));
    QVERIFY(table && edit && button);

    edit->setText(QStringLiteral("Bryant"));
    button->click();
    QCOMPARE(table->rowCount(), 1);
    QCOMPARE(table->item(0, 0)->text(), QStringLiteral("B-1002"));

    edit->setText(QStringLiteral("查无此书"));
    button->click();
    QCOMPARE(table->rowCount(), 0);

    edit->clear();
    button->click();
    QCOMPARE(table->rowCount(), 2);
}

void TestCatalogUi::inactiveBooksHiddenUntilToggled()
{
    CatalogService service(m_db);
    UserSession admin;
    admin.userId = 1;
    admin.role = UserRole::Admin;

    AdminCatalogPage page(&service, admin);
    auto *table = page.findChild<QTableWidget *>(QStringLiteral("bookTable"));
    auto *toggle = page.findChild<QCheckBox *>(QStringLiteral("showInactiveCheck"));
    QVERIFY(table && toggle);

    QCOMPARE(table->rowCount(), 2);
    toggle->setChecked(true);
    QCOMPARE(table->rowCount(), 3);
    const int inactiveRow = rowOfCode(table, QStringLiteral("B-1003"));
    QVERIFY(inactiveRow >= 0);
    QCOMPARE(table->item(inactiveRow, 6)->text(), QStringLiteral("已下架"));
    toggle->setChecked(false);
    QCOMPARE(table->rowCount(), 2);
}

void TestCatalogUi::selectionDrivesButtons()
{
    CatalogService service(m_db);
    UserSession admin;
    admin.userId = 1;
    admin.role = UserRole::Admin;

    AdminCatalogPage page(&service, admin);
    auto *table = page.findChild<QTableWidget *>(QStringLiteral("bookTable"));
    auto *editButton = page.findChild<QPushButton *>(QStringLiteral("editButton"));
    auto *offButton = page.findChild<QPushButton *>(QStringLiteral("deactivateButton"));
    auto *onButton = page.findChild<QPushButton *>(QStringLiteral("reactivateButton"));
    QVERIFY(table && editButton && offButton && onButton);

    QVERIFY(!editButton->isEnabled());
    QVERIFY(!offButton->isEnabled());
    QVERIFY(!onButton->isEnabled());

    table->selectRow(rowOfCode(table, QStringLiteral("B-1001")));
    QVERIFY(editButton->isEnabled());
    QVERIFY(offButton->isEnabled());
    QVERIFY(!onButton->isEnabled());

    auto *toggle = page.findChild<QCheckBox *>(QStringLiteral("showInactiveCheck"));
    toggle->setChecked(true);
    table->selectRow(rowOfCode(table, QStringLiteral("B-1003"))); // 已下架那一行
    QVERIFY(editButton->isEnabled());
    QVERIFY(!offButton->isEnabled());
    QVERIFY(onButton->isEnabled());
}

void TestCatalogUi::loanPageRendersRecords()
{
    FakeLoanQuery fake;
    LoanRecord returned;
    returned.id = 1;
    returned.bookId = 1;
    returned.bookCode = QStringLiteral("B-1001");
    returned.bookTitle = QStringLiteral("算法导论");
    returned.readerId = 2;
    returned.readerName = QStringLiteral("张同学");
    returned.borrowedAt = QStringLiteral("2026-03-01T09:30:00Z");
    returned.returnedAt = QStringLiteral("2026-03-05T10:00:00Z");

    LoanRecord open = returned;
    open.id = 2;
    open.bookCode = QStringLiteral("B-1002");
    open.bookTitle = QStringLiteral("深入理解计算机系统");
    open.borrowedAt = QStringLiteral("2026-03-06T14:10:00Z");
    open.returnedAt.clear();

    fake.result.loans = {returned, open};

    UserSession admin;
    admin.userId = 1;
    admin.role = UserRole::Admin;

    AdminLoanPage page(&fake, admin);
    auto *table = page.findChild<QTableWidget *>(QStringLiteral("loanTable"));
    auto *summary = page.findChild<QLabel *>(QStringLiteral("summaryLabel"));
    QVERIFY(table && summary);

    QCOMPARE(table->rowCount(), 2);
    QCOMPARE(table->item(0, 6)->text(), QStringLiteral("已归还"));
    QCOMPARE(table->item(1, 5)->text(), QStringLiteral("—"));
    QCOMPARE(table->item(1, 6)->text(), QStringLiteral("未归还"));
    QVERIFY(summary->text().contains(QStringLiteral("2")));
    QVERIFY(summary->text().contains(QStringLiteral("1")));
}

void TestCatalogUi::loanPageShowsFailureMessage()
{
    FakeLoanQuery fake;
    fake.result.error = BusinessError::PermissionDenied;
    fake.result.message = QStringLiteral("只有管理员可以查看全馆借阅记录");

    UserSession reader;
    reader.userId = 2;
    reader.role = UserRole::Reader;

    AdminLoanPage page(&fake, reader);
    auto *table = page.findChild<QTableWidget *>(QStringLiteral("loanTable"));
    auto *summary = page.findChild<QLabel *>(QStringLiteral("summaryLabel"));
    QVERIFY(table && summary);

    QCOMPARE(table->rowCount(), 0);
    QCOMPARE(summary->text(), fake.result.message);
}

void TestCatalogUi::statsLabelReflectsFilters()
{
    CatalogService service(m_db);
    UserSession admin;
    admin.userId = 1;
    admin.role = UserRole::Admin;

    AdminCatalogPage page(&service, admin);
    auto *stats = page.findChild<QLabel *>(QStringLiteral("statsLabel"));
    auto *table = page.findChild<QTableWidget *>(QStringLiteral("bookTable"));
    auto *toggle = page.findChild<QCheckBox *>(QStringLiteral("showInactiveCheck"));
    auto *edit = page.findChild<QLineEdit *>(QStringLiteral("searchEdit"));
    auto *search = page.findChild<QPushButton *>(QStringLiteral("searchButton"));
    QVERIFY(stats && table && toggle && edit && search);

    // 默认只统计在架书目：2 种、4 册（3 + 1）
    QVERIFY2(stats->text().contains(QStringLiteral("2 种书目")), qPrintable(stats->text()));
    QVERIFY2(stats->text().contains(QStringLiteral("4 册馆藏")), qPrintable(stats->text()));
    QVERIFY2(stats->text().contains(QStringLiteral("受筛选影响")), qPrintable(stats->text()));

    // 包含已下架书目：3 种、6 册（3 + 1 + 2），不受筛选影响
    toggle->setChecked(true);
    QVERIFY2(stats->text().contains(QStringLiteral("3 种书目")), qPrintable(stats->text()));
    QVERIFY2(stats->text().contains(QStringLiteral("6 册馆藏")), qPrintable(stats->text()));
    QVERIFY2(stats->text().contains(QStringLiteral("未受筛选影响")), qPrintable(stats->text()));

    // 关键字筛选：只统计命中的 1 种、3 册
    edit->setText(QStringLiteral("Cormen"));
    search->click();
    QVERIFY2(stats->text().contains(QStringLiteral("1 种书目")), qPrintable(stats->text()));
    QVERIFY2(stats->text().contains(QStringLiteral("3 册馆藏")), qPrintable(stats->text()));
    QVERIFY2(stats->text().contains(QStringLiteral("受筛选影响")), qPrintable(stats->text()));
}

void TestCatalogUi::thousandCopyDatasetShows68Kinds1000Copies()
{
    // 模拟 3 号的千册演示库：68 种，48 种各 15 册 + 20 种各 14 册 = 1,000 册，其中 3 种已下架。
    QSqlQuery clear(m_db);
    QVERIFY(clear.exec(QStringLiteral("DELETE FROM loans")));
    QVERIFY(clear.exec(QStringLiteral("DELETE FROM books")));

    QSqlQuery insert(m_db);
    insert.prepare(QStringLiteral(
        "INSERT INTO books (code, title, author, total_count, available_count, is_active) "
        "VALUES (?, ?, ?, ?, ?, ?)"));
    for (int i = 0; i < 68; ++i) {
        const bool inactive = i >= 65;
        const int total = i < 48 ? 15 : 14;
        insert.addBindValue(QStringLiteral("K-%1").arg(i + 1));
        insert.addBindValue(QStringLiteral("千册测试书 %1").arg(i + 1));
        insert.addBindValue(QStringLiteral("测试作者"));
        insert.addBindValue(total);
        insert.addBindValue(total);
        insert.addBindValue(inactive ? 0 : 1);
        QVERIFY2(insert.exec(), qPrintable(insert.lastError().text()));
    }

    CatalogService service(m_db);
    UserSession admin;
    admin.userId = 1;
    admin.role = UserRole::Admin;

    AdminCatalogPage page(&service, admin);
    auto *stats = page.findChild<QLabel *>(QStringLiteral("statsLabel"));
    auto *toggle = page.findChild<QCheckBox *>(QStringLiteral("showInactiveCheck"));
    QVERIFY(stats && toggle);

    toggle->setChecked(true);
    QVERIFY2(stats->text().contains(QStringLiteral("68 种书目")), qPrintable(stats->text()));
    QVERIFY2(stats->text().contains(QStringLiteral("1,000 册馆藏")), qPrintable(stats->text()));
    QVERIFY2(stats->text().contains(QStringLiteral("未受筛选影响")), qPrintable(stats->text()));
}

void TestCatalogUi::longTextExposesFullContentInTooltip()
{
    const QString longTitle = QStringLiteral(
        "A Very Long Book Title That Will Definitely Be Truncated In The Table Column: "
        "深入理解计算机系统（原书第三版）程序的链接、加载与运行时库机制详解");
    const QString longAuthor = QStringLiteral(
        "Randal E. Bryant, David R. O'Hallaron, 龚奕利, 贺莲, 某位名字非常非常长的中文作者");

    QSqlQuery insert(m_db);
    insert.prepare(QStringLiteral(
        "INSERT INTO books (code, title, author, total_count, available_count, is_active) "
        "VALUES ('LONG-0001', ?, ?, 2, 2, 1)"));
    insert.addBindValue(longTitle);
    insert.addBindValue(longAuthor);
    QVERIFY2(insert.exec(), qPrintable(insert.lastError().text()));

    CatalogService service(m_db);
    UserSession admin;
    admin.userId = 1;
    admin.role = UserRole::Admin;

    AdminCatalogPage page(&service, admin);
    auto *table = page.findChild<QTableWidget *>(QStringLiteral("bookTable"));
    QVERIFY(table);

    const int row = rowOfCode(table, QStringLiteral("LONG-0001"));
    QVERIFY(row >= 0);
    QCOMPARE(table->item(row, 1)->toolTip(), longTitle);
    QCOMPARE(table->item(row, 2)->toolTip(), longAuthor);
    QCOMPARE(table->item(row, 0)->toolTip(), QStringLiteral("LONG-0001"));

    // 双击仍可进入编辑对话框查看全部字段
    QVERIFY(table->item(row, 1)->flags().testFlag(Qt::ItemIsEnabled));
}

void TestCatalogUi::loanPageExposesFullContentInTooltip()
{
    const QString longCode = QStringLiteral("VERY-LONG-BOOK-CODE-2026-0000000000000001");
    const QString longTitle = QStringLiteral(
        "An Extremely Long Borrowed Book Title用于验证借阅记录表格截断后仍可查看完整书名");

    FakeLoanQuery fake;
    LoanRecord loan;
    loan.id = 42;
    loan.bookId = 1;
    loan.bookCode = longCode;
    loan.bookTitle = longTitle;
    loan.readerId = 2;
    loan.readerName = QStringLiteral("张同学（学号 2026000000000000001）");
    loan.borrowedAt = QStringLiteral("2026-03-01T09:30:00Z");
    loan.returnedAt = QStringLiteral("2026-03-05T10:00:00Z");
    fake.result.loans = {loan};

    UserSession admin;
    admin.userId = 1;
    admin.role = UserRole::Admin;

    AdminLoanPage page(&fake, admin);
    auto *table = page.findChild<QTableWidget *>(QStringLiteral("loanTable"));
    QVERIFY(table);
    QCOMPARE(table->rowCount(), 1);
    QVERIFY(table->item(0, 1)->toolTip().contains(longCode));
    QCOMPARE(table->item(0, 2)->toolTip(), QStringLiteral("书名：%1").arg(longTitle));
    QVERIFY(table->item(0, 3)->toolTip().contains(QStringLiteral("2026000000000000001")));
    QVERIFY(table->item(0, 0)->toolTip().contains(QStringLiteral("42")));
}

QTEST_MAIN(TestCatalogUi)
#include "tst_catalog_ui.moc"

