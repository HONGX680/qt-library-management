// 1 号模块的本地演示程序（不是正式入口；正式入口由 4 号的 src/main.cpp 提供）。
//
// 作用：在真实的 SQLite 库上跑通「图书管理 + 全馆借阅记录」两个页面，便于自测与截图。
// 用法：catalog_demo [--screenshot <png>] [--tab 0|1]

#include "catalog/admin_catalog_page.h"
#include "catalog/admin_loan_page.h"
#include "catalog/book_service.h"
#include "catalog/loan_query.h"
#include "common/session.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QFile>
#include <QFont>
#include <QMainWindow>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStatusBar>
#include <QTabWidget>
#include <QTimer>
#include <QVariant>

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
    if (!schema.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qWarning("无法打开建表脚本: %s", CATALOG_SCHEMA_FILE);
        return false;
    }

    const QStringList statements = splitSqlStatements(QString::fromUtf8(schema.readAll()));
    for (const QString &statement : statements) {
        QSqlQuery query(db);
        if (!query.exec(statement)) {
            qWarning("建表失败: %s", qPrintable(query.lastError().text()));
            return false;
        }
    }
    return true;
}

bool seedDemoData(QSqlDatabase db)
{
    const QStringList statements = {
        QStringLiteral("INSERT INTO users (id, username, display_name, password_hash, role, is_active) VALUES "
                       "(1, 'admin', '王管理员', 'demo-hash', 'admin', 1),"
                       "(2, 'reader01', '张同学', 'demo-hash', 'reader', 1),"
                       "(3, 'reader02', '李同学', 'demo-hash', 'reader', 1)"),
        QStringLiteral("INSERT INTO books (code, title, author, total_count, available_count, is_active) VALUES "
                       "('B-1001', '算法导论（第三版）', 'Thomas H. Cormen', 4, 3, 1),"
                       "('B-1002', '深入理解计算机系统', 'Randal E. Bryant', 2, 1, 1),"
                       "('B-1003', 'C++ Primer（第 5 版）', 'Stanley B. Lippman', 3, 3, 1),"
                       "('B-1004', '数据库系统概念', 'Abraham Silberschatz', 1, 0, 1),"
                       "('B-1005', '人月神话', 'Frederick P. Brooks', 2, 2, 1),"
                       "('B-1006', '设计模式', 'Erich Gamma', 1, 0, 0)"),
        QStringLiteral("INSERT INTO loans (book_id, reader_id, borrowed_at, returned_at) VALUES "
                       "(1, 2, '2026-03-02T09:30:00Z', '2026-03-09T10:05:00Z'),"
                       "(2, 2, '2026-03-06T14:10:00Z', NULL),"
                       "(4, 3, '2026-03-08T16:40:00Z', NULL),"
                       "(6, 3, '2026-02-20T10:00:00Z', '2026-03-01T09:00:00Z'),"
                       "(1, 3, '2026-03-10T11:20:00Z', '2026-03-12T15:00:00Z')"),
    };

    for (const QString &sql : statements) {
        QSqlQuery query(db);
        if (!query.exec(sql)) {
            qWarning("演示数据写入失败: %s", qPrintable(query.lastError().text()));
            return false;
        }
    }
    return true;
}

// 临时替身：3 号的 listLoans 尚未合入时，用直连 SQL 顶替，只为演示页面。
// 联调时删除本类，改为注入 3 号 CirculationService。
class DemoTemporaryLoanQuery : public ILoanQuery {
public:
    explicit DemoTemporaryLoanQuery(QSqlDatabase db)
        : m_db(std::move(db))
    {
    }

    LoanListResult listLoans(const UserSession &session) override
    {
        LoanListResult result;
        if (!session.isValid()) {
            result.error = BusinessError::NotAuthenticated;
            result.message = QStringLiteral("登录状态已失效，请重新登录");
            return result;
        }

        QString sql = QStringLiteral(
            "SELECT l.id, l.book_id, b.code, b.title, l.reader_id, u.display_name, "
            "l.borrowed_at, COALESCE(l.returned_at, '') "
            "FROM loans l JOIN books b ON b.id = l.book_id JOIN users u ON u.id = l.reader_id");
        if (!session.isAdmin())
            sql += QStringLiteral(" WHERE l.reader_id = ?");
        sql += QStringLiteral(" ORDER BY l.borrowed_at DESC, l.id DESC");

        QSqlQuery query(m_db);
        query.prepare(sql);
        if (!session.isAdmin())
            query.addBindValue(session.userId);
        if (!query.exec()) {
            result.error = BusinessError::DatabaseError;
            result.message = query.lastError().text();
            return result;
        }

        while (query.next()) {
            LoanRecord loan;
            loan.id = query.value(0).toInt();
            loan.bookId = query.value(1).toInt();
            loan.bookCode = query.value(2).toString();
            loan.bookTitle = query.value(3).toString();
            loan.readerId = query.value(4).toInt();
            loan.readerName = query.value(5).toString();
            loan.borrowedAt = query.value(6).toString();
            loan.returnedAt = query.value(7).toString();
            result.loans.append(loan);
        }
        return result;
    }

private:
    QSqlDatabase m_db;
};

} // namespace

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("QtLibraryCatalogDemo"));

    QFont font(QStringLiteral("Microsoft YaHei"));
    font.setPointSize(10);
    app.setFont(font);

    QCommandLineParser parser;
    parser.addHelpOption();
    const QCommandLineOption screenshotOption(QStringLiteral("screenshot"),
                                              QStringLiteral("渲染窗口到 PNG 后退出"),
                                              QStringLiteral("path"));
    const QCommandLineOption tabOption(QStringLiteral("tab"),
                                       QStringLiteral("启动时显示的页签：0 图书管理，1 借阅记录"),
                                       QStringLiteral("index"));
    parser.addOption(screenshotOption);
    parser.addOption(tabOption);
    parser.process(app);

    const QString workBase = QDir::currentPath() + QStringLiteral("/.test-work");
    QDir().mkpath(workBase);
    const QString demoDbPath = workBase + QStringLiteral("/library_demo.db");
    QFile::remove(demoDbPath); // 每次演示都从干净的库开始
    QFile::remove(demoDbPath + QStringLiteral("-journal"));

    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"));
    db.setDatabaseName(demoDbPath);
    if (!db.open()) {
        qWarning("无法打开数据库: %s", qPrintable(db.lastError().text()));
        return 1;
    }

    QSqlQuery pragma(db);
    pragma.exec(QStringLiteral("PRAGMA foreign_keys = ON"));

    if (!applySchema(db) || !seedDemoData(db))
        return 1;

    UserSession session;
    session.userId = 1;
    session.role = UserRole::Admin;
    session.displayName = QStringLiteral("王管理员");

    CatalogService service(db);
    DemoTemporaryLoanQuery loanQuery(db);

    QMainWindow window;
    window.setWindowTitle(QStringLiteral("Qt 图书馆管理系统 · 管理员（1 号模块演示）"));
    window.resize(1120, 680);

    auto *tabs = new QTabWidget(&window);
    tabs->addTab(new AdminCatalogPage(&service, session, tabs), QStringLiteral("图书管理"));
    tabs->addTab(new AdminLoanPage(&loanQuery, session, tabs), QStringLiteral("全馆借阅记录"));
    window.setCentralWidget(tabs);
    window.statusBar()->showMessage(
        QStringLiteral("演示数据来自本地 SQLite 临时库；借出 / 归还由 3 号的借还业务写入。"));

    const QString tabArgument = parser.value(tabOption);
    if (!tabArgument.isEmpty())
        tabs->setCurrentIndex(qBound(0, tabArgument.toInt(), tabs->count() - 1));

    window.show();

    if (parser.isSet(screenshotOption)) {
        const QString path = parser.value(screenshotOption);
        QTimer::singleShot(500, &app, [&window, path, &app]() {
            const QPixmap shot = window.grab();
            if (!shot.save(path))
                qWarning("截图保存失败: %s", qPrintable(path));
            app.quit();
        });
    }

    return app.exec();
}

