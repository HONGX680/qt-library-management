#include "in_memory_account_repository.h"

#include <algorithm>

InMemoryAccountRepository::InMemoryAccountRepository(
    const QList<AccountRecord> &initialAccounts)
    : m_accounts(initialAccounts)
{
}

std::optional<AccountRecord> InMemoryAccountRepository::findByUsername(
    const QString &username) const
{
    const auto found = std::find_if(
        m_accounts.cbegin(), m_accounts.cend(), [&username](const AccountRecord &account) {
            return account.username == username;
        });
    if (found == m_accounts.cend()) {
        return std::nullopt;
    }
    return *found;
}

std::optional<AccountRecord> InMemoryAccountRepository::findById(int id) const
{
    const auto found =
        std::find_if(m_accounts.cbegin(), m_accounts.cend(), [id](const AccountRecord &account) {
            return account.id == id;
        });
    if (found == m_accounts.cend()) {
        return std::nullopt;
    }
    return *found;
}

QList<AccountRecord> InMemoryAccountRepository::listReaders() const
{
    QList<AccountRecord> readers;
    for (const auto &account : m_accounts) {
        if (account.role == UserRole::Reader) {
            readers.append(account);
        }
    }
    return readers;
}

AccountOperationResult InMemoryAccountRepository::createReader(const AccountRecord &account)
{
    if (usernameExists(account.username)) {
        return AccountOperationResult::failure(AccountError::UsernameTaken,
                                               QStringLiteral("该用户名已被使用"));
    }

    AccountRecord created = account;
    created.id = account.id > 0 ? account.id : nextId();
    created.role = UserRole::Reader;
    m_accounts.append(created);
    return AccountOperationResult::success();
}

AccountOperationResult InMemoryAccountRepository::updateReader(const AccountRecord &account,
                                                              bool replacePassword)
{
    const auto found = std::find_if(
        m_accounts.begin(), m_accounts.end(), [&account](const AccountRecord &candidate) {
            return candidate.id == account.id;
        });
    if (found == m_accounts.end()) {
        return AccountOperationResult::failure(AccountError::NotFound,
                                               QStringLiteral("未找到该读者账号"));
    }
    if (usernameExists(account.username, account.id)) {
        return AccountOperationResult::failure(AccountError::UsernameTaken,
                                               QStringLiteral("该用户名已被使用"));
    }

    const QString existingPasswordHash = found->passwordHash;
    *found = account;
    found->role = UserRole::Reader;
    if (!replacePassword) {
        found->passwordHash = existingPasswordHash;
    }
    return AccountOperationResult::success();
}

AccountOperationResult InMemoryAccountRepository::setReaderActive(int id, bool isActive)
{
    const auto found =
        std::find_if(m_accounts.begin(), m_accounts.end(), [id](const AccountRecord &account) {
            return account.id == id && account.role == UserRole::Reader;
        });
    if (found == m_accounts.end()) {
        return AccountOperationResult::failure(AccountError::NotFound,
                                               QStringLiteral("未找到该读者账号"));
    }

    found->isActive = isActive;
    return AccountOperationResult::success();
}

bool InMemoryAccountRepository::usernameExists(const QString &username, int ignoredId) const
{
    return std::any_of(
        m_accounts.cbegin(), m_accounts.cend(), [&username, ignoredId](const AccountRecord &account) {
            return account.id != ignoredId && account.username == username;
        });
}

int InMemoryAccountRepository::nextId() const
{
    int maximumId = 0;
    for (const auto &account : m_accounts) {
        maximumId = std::max(maximumId, account.id);
    }
    return maximumId + 1;
}
