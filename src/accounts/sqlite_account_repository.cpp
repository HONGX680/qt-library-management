#include "sqlite_account_repository.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

#include <QDebug>

namespace {
constexpr auto kSelectColumns =
    "id, username, display_name, password_hash, role, is_active";

AccountOperationResult storageFailure()
{
    return AccountOperationResult::failure(AccountError::Storage,
                                           QStringLiteral("账号数据保存失败，请稍后重试"));
}

std::optional<AccountRecord> readAccount(const QSqlQuery &query)
{
    const auto role = roleFromString(query.value(4).toString());
    if (!role) {
        qWarning() << "Unknown account role:" << query.value(4).toString();
        return std::nullopt;
    }

    AccountRecord account;
    account.id = query.value(0).toInt();
    account.username = query.value(1).toString();
    account.displayName = query.value(2).toString();
    account.passwordHash = query.value(3).toString();
    account.role = *role;
    account.isActive = query.value(5).toInt() != 0;
    return account;
}

bool isUniqueConstraintError(const QSqlError &error)
{
    return error.databaseText().contains(QStringLiteral("UNIQUE"), Qt::CaseInsensitive)
           || error.text().contains(QStringLiteral("UNIQUE"), Qt::CaseInsensitive);
}
} // namespace

SqliteAccountRepository::SqliteAccountRepository(const QSqlDatabase &database)
    : m_database(database)
{
}

std::optional<AccountRecord> SqliteAccountRepository::findByUsername(
    const QString &username) const
{
    if (!isReady()) {
        return std::nullopt;
    }

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("SELECT %1 FROM users WHERE username = ? LIMIT 1")
                      .arg(QString::fromLatin1(kSelectColumns)));
    query.addBindValue(username);
    if (!query.exec()) {
        qWarning() << "Failed to find account by username:" << query.lastError().text();
        return std::nullopt;
    }
    if (!query.next()) {
        return std::nullopt;
    }
    return readAccount(query);
}

std::optional<AccountRecord> SqliteAccountRepository::findById(int id) const
{
    if (!isReady()) {
        return std::nullopt;
    }

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("SELECT %1 FROM users WHERE id = ? LIMIT 1")
                      .arg(QString::fromLatin1(kSelectColumns)));
    query.addBindValue(id);
    if (!query.exec()) {
        qWarning() << "Failed to find account by id:" << query.lastError().text();
        return std::nullopt;
    }
    if (!query.next()) {
        return std::nullopt;
    }
    return readAccount(query);
}

QList<AccountRecord> SqliteAccountRepository::listReaders() const
{
    QList<AccountRecord> readers;
    if (!isReady()) {
        return readers;
    }

    QSqlQuery query(m_database);
    query.prepare(
        QStringLiteral("SELECT %1 FROM users WHERE role = 'reader' ORDER BY username")
            .arg(QString::fromLatin1(kSelectColumns)));
    if (!query.exec()) {
        qWarning() << "Failed to list reader accounts:" << query.lastError().text();
        return readers;
    }
    while (query.next()) {
        if (const auto account = readAccount(query)) {
            readers.append(*account);
        }
    }
    return readers;
}

AccountOperationResult SqliteAccountRepository::createReader(const AccountRecord &account)
{
    if (!isReady()) {
        return storageFailure();
    }
    if (findByUsername(account.username)) {
        return AccountOperationResult::failure(AccountError::UsernameTaken,
                                               QStringLiteral("该用户名已被使用"));
    }

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
        "INSERT INTO users "
        "(username, display_name, password_hash, role, is_active) "
        "VALUES (?, ?, ?, 'reader', ?)"));
    query.addBindValue(account.username);
    query.addBindValue(account.displayName);
    query.addBindValue(account.passwordHash);
    query.addBindValue(account.isActive ? 1 : 0);
    if (!query.exec()) {
        if (isUniqueConstraintError(query.lastError())) {
            return AccountOperationResult::failure(AccountError::UsernameTaken,
                                                   QStringLiteral("该用户名已被使用"));
        }
        qWarning() << "Failed to create reader account:" << query.lastError().text();
        return storageFailure();
    }
    return AccountOperationResult::success();
}

AccountOperationResult SqliteAccountRepository::updateReader(const AccountRecord &account,
                                                            bool replacePassword)
{
    if (!isReady()) {
        return storageFailure();
    }
    if (!findById(account.id)) {
        return AccountOperationResult::failure(AccountError::NotFound,
                                               QStringLiteral("未找到该读者账号"));
    }

    QSqlQuery query(m_database);
    if (replacePassword) {
        query.prepare(QStringLiteral(
            "UPDATE users SET username = ?, display_name = ?, password_hash = ? "
            "WHERE id = ? AND role = 'reader'"));
        query.addBindValue(account.username);
        query.addBindValue(account.displayName);
        query.addBindValue(account.passwordHash);
        query.addBindValue(account.id);
    } else {
        query.prepare(QStringLiteral(
            "UPDATE users SET username = ?, display_name = ? "
            "WHERE id = ? AND role = 'reader'"));
        query.addBindValue(account.username);
        query.addBindValue(account.displayName);
        query.addBindValue(account.id);
    }

    if (!query.exec()) {
        if (isUniqueConstraintError(query.lastError())) {
            return AccountOperationResult::failure(AccountError::UsernameTaken,
                                                   QStringLiteral("该用户名已被使用"));
        }
        qWarning() << "Failed to update reader account:" << query.lastError().text();
        return storageFailure();
    }
    return AccountOperationResult::success();
}

AccountOperationResult SqliteAccountRepository::setReaderActive(int id, bool isActive)
{
    if (!isReady()) {
        return storageFailure();
    }
    if (!findById(id)) {
        return AccountOperationResult::failure(AccountError::NotFound,
                                               QStringLiteral("未找到该读者账号"));
    }

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
        "UPDATE users SET is_active = ? WHERE id = ? AND role = 'reader'"));
    query.addBindValue(isActive ? 1 : 0);
    query.addBindValue(id);
    if (!query.exec()) {
        if (query.lastError().databaseText().contains(QStringLiteral("reader_has_active_loans"))) {
            return AccountOperationResult::failure(
                AccountError::ActiveLoans,
                QStringLiteral("该读者仍有未归还图书，归还后再停用账号"));
        }
        qWarning() << "Failed to update reader status:" << query.lastError().text();
        return storageFailure();
    }
    return AccountOperationResult::success();
}

bool SqliteAccountRepository::isReady() const
{
    if (m_database.isValid() && m_database.isOpen()) {
        return true;
    }
    qWarning() << "Account database is not open";
    return false;
}
