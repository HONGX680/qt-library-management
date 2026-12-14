#include "library_database.h"

#include "accounts/password_hasher.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QStringList>
#include <QUuid>
#include <QVariant>

namespace {
constexpr int demoApplicationId = 0x5154444d; // QTDM

bool fail(QString *error, const QString &message)
{
    if (error) {
        *error = message;
    }
    return false;
}

bool execute(const QSqlDatabase &database, const QString &statement, QString *error)
{
    QSqlQuery query(database);
    return query.exec(statement)
        || fail(error, QStringLiteral("数据库操作失败：%1").arg(query.lastError().text()));
}

template <typename Write>
bool writeTransaction(const QSqlDatabase &database, QString *error, Write write)
{
    if (!execute(database, QStringLiteral("BEGIN IMMEDIATE"), error)) {
        return false;
    }
    if (write() && execute(database, QStringLiteral("COMMIT"), error)) {
        return true;
    }
    execute(database, QStringLiteral("ROLLBACK"), nullptr);
    return false;
}

std::optional<int> readInteger(const QSqlDatabase &database, const QString &sql, QString *error)
{
    QSqlQuery query(database);
    if (!query.exec(sql) || !query.next()) {
        fail(error, QStringLiteral("无法读取数据库状态：%1").arg(query.lastError().text()));
        return std::nullopt;
    }
    return query.value(0).toInt();
}

// Bundled scripts end each statement on its own line. A trigger extends through its END; line.
// The caller controls the transaction so that additional provisioning succeeds or rolls back with it.
std::optional<QStringList> readProvisioningScript(const QString &path, const QString &begin,
                                                  QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        fail(error, QStringLiteral("无法读取数据库脚本：%1").arg(path));
        return std::nullopt;
    }

    QStringList statements;
    QString statement;
    bool inTrigger = false;
    for (const QString &line : QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'))) {
        const QString trimmed = line.trimmed();
        if (trimmed.isEmpty() || trimmed.startsWith(QStringLiteral("--"))) {
            continue;
        }
        if (statement.isEmpty()) {
            inTrigger = trimmed.startsWith(QStringLiteral("CREATE TRIGGER "), Qt::CaseInsensitive);
        }
        statement += trimmed + QLatin1Char('\n');
        const bool finished = inTrigger
            ? trimmed.compare(QStringLiteral("END;"), Qt::CaseInsensitive) == 0
            : trimmed.endsWith(QLatin1Char(';'));
        if (finished) {
            statements.append(statement.trimmed());
            statement.clear();
        }
    }
    if (!statement.isEmpty() || statements.size() < 4
        || statements.at(0) != QStringLiteral("PRAGMA foreign_keys = ON;")
        || statements.at(1) != begin + QLatin1Char(';')
        || statements.last() != QStringLiteral("COMMIT;")) {
        fail(error, QStringLiteral("数据库脚本的事务格式无效：%1").arg(path));
        return std::nullopt;
    }
    return statements.mid(2, statements.size() - 3);
}

bool executeScript(const QSqlDatabase &database, const QStringList &statements, QString *error)
{
    for (const QString &statement : statements) {
        if (!execute(database, statement, error)) {
            return false;
        }
    }
    return true;
}

bool setDemoPassword(const QSqlDatabase &database, const QString &username, const QString &hash,
                     QString *error)
{
    QSqlQuery query(database);
    if (!query.prepare(QStringLiteral(
            "UPDATE users SET password_hash = ? WHERE username = ? AND password_hash = ?"))) {
        return fail(error, QStringLiteral("无法设置演示账号密码：%1").arg(query.lastError().text()));
    }
    query.addBindValue(hash);
    query.addBindValue(username);
    query.addBindValue(QStringLiteral("!demo-login-unconfigured!"));
    if (!query.exec() || query.numRowsAffected() != 1) {
        return fail(error, QStringLiteral("无法设置演示账号密码：%1").arg(username));
    }
    return true;
}
} // namespace

LibraryDatabase::~LibraryDatabase()
{
    close();
}

bool LibraryDatabase::open(const QString &databasePath, QString *error)
{
    if (m_database.isOpen()) {
        return fail(error, QStringLiteral("数据库已打开。"));
    }
    if (databasePath.isEmpty()
        || (databasePath != QStringLiteral(":memory:")
            && !QDir().mkpath(QFileInfo(databasePath).absolutePath()))) {
        return fail(error, QStringLiteral("无法创建数据库目录。"));
    }
    if (!QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE"))) {
        return fail(error, QStringLiteral("缺少 Qt SQLite 驱动。"));
    }

    m_connectionName = QUuid::createUuid().toString(QUuid::WithoutBraces);
    m_database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    m_database.setConnectOptions(QStringLiteral("QSQLITE_BUSY_TIMEOUT=5000"));
    m_database.setDatabaseName(databasePath);
    if (!m_database.open()) {
        fail(error, QStringLiteral("无法打开数据库：%1").arg(m_database.lastError().text()));
        close();
        return false;
    }

    if (!execute(m_database, QStringLiteral("PRAGMA foreign_keys = ON"), error)) {
        close();
        return false;
    }
    const auto foreignKeys = readInteger(m_database, QStringLiteral("PRAGMA foreign_keys"), error);
    if (!foreignKeys || *foreignKeys != 1) {
        fail(error, QStringLiteral("SQLite 外键检查未启用。"));
        close();
        return false;
    }

    const auto schema = readProvisioningScript(QStringLiteral(":/database/schema.sql"),
                                               QStringLiteral("BEGIN"), error);
    if (!schema || !writeTransaction(m_database, error, [&] {
            return executeScript(m_database, *schema, error);
        })) {
        close();
        return false;
    }
    return true;
}

void LibraryDatabase::close()
{
    if (!m_connectionName.isEmpty()) {
        m_database.close();
        m_database = QSqlDatabase();
        QSqlDatabase::removeDatabase(m_connectionName);
        m_connectionName.clear();
    }
}

QSqlDatabase LibraryDatabase::database() const
{
    return m_database;
}

std::optional<bool> LibraryDatabase::hasUsers(QString *error) const
{
    if (!m_database.isOpen()) {
        fail(error, QStringLiteral("数据库尚未打开。"));
        return std::nullopt;
    }
    const auto result = readInteger(m_database, QStringLiteral("SELECT EXISTS (SELECT 1 FROM users)"),
                                    error);
    if (!result) {
        return std::nullopt;
    }
    return *result != 0;
}

bool LibraryDatabase::createInitialAdmin(const QString &username, const QString &passwordHash,
                                         QString *error)
{
    const QString login = username.trimmed();
    if (!m_database.isOpen() || login.isEmpty() || passwordHash.isEmpty()) {
        return fail(error, QStringLiteral("管理员初始化参数无效。"));
    }
    QSqlQuery query(m_database);
    if (!query.prepare(QStringLiteral(
            "INSERT INTO users (username, display_name, password_hash, role, is_active) "
            "SELECT ?, ?, ?, 'admin', 1 WHERE NOT EXISTS (SELECT 1 FROM users)"))) {
        return fail(error, QStringLiteral("无法创建管理员：%1").arg(query.lastError().text()));
    }
    query.addBindValue(login);
    query.addBindValue(QStringLiteral("系统管理员"));
    query.addBindValue(passwordHash);
    if (!query.exec()) {
        return fail(error, QStringLiteral("无法创建管理员：%1").arg(query.lastError().text()));
    }
    if (query.numRowsAffected() != 1) {
        return fail(error, QStringLiteral("已有用户，无法再次创建初始管理员。"));
    }
    return true;
}

bool LibraryDatabase::seedDemo(const PasswordHasher &passwordHasher, QString *error)
{
    if (!m_database.isOpen()) {
        return fail(error, QStringLiteral("数据库尚未打开。"));
    }
    return writeTransaction(m_database, error, [&] {
        const auto appId = readInteger(m_database, QStringLiteral("PRAGMA application_id"), error);
        if (!appId) {
            return false;
        }
        if (*appId == demoApplicationId) {
            return true;
        }

        const auto hasData = readInteger(m_database, QStringLiteral(
            "SELECT EXISTS (SELECT 1 FROM users) OR EXISTS (SELECT 1 FROM books) "
            "OR EXISTS (SELECT 1 FROM loans)"), error);
        if (!hasData) {
            return false;
        }
        if (*appId != 0 || *hasData) {
            return fail(error, QStringLiteral("此数据库已有数据，演示数据需要一个空白数据库。"));
        }

        const auto statements = readProvisioningScript(QStringLiteral(":/database/demo-data.sql"),
                                                        QStringLiteral("BEGIN IMMEDIATE"), error);
        if (!statements || !executeScript(m_database, *statements, error)) {
            return false;
        }

        if (!setDemoPassword(m_database, QStringLiteral("demo-admin"),
                             passwordHasher.hashPassword(QStringLiteral("Admin123")), error)) {
            return false;
        }
        for (const QString &name : {QStringLiteral("demo-reader-a"), QStringLiteral("demo-reader-b"),
                                    QStringLiteral("demo-reader-disabled")}) {
            if (!setDemoPassword(m_database, name,
                                 passwordHasher.hashPassword(QStringLiteral("Reader123")), error)) {
                return false;
            }
        }
        return execute(m_database, QStringLiteral("PRAGMA application_id = %1").arg(demoApplicationId),
                       error);
    });
}
