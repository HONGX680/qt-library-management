#include "reader_account_service.h"

#include "account_repository.h"
#include "password_hasher.h"

#include <QRegularExpression>

#include <algorithm>

namespace {
constexpr int kMinimumPasswordLength = 6;
constexpr int kMaximumPasswordLength = 72;

bool hasAdminAccess(const UserSession &session)
{
    return session.isValid() && session.isAdmin();
}

AccountOperationResult unauthorizedResult()
{
    return AccountOperationResult::failure(AccountError::Unauthorized,
                                           QStringLiteral("当前账号无权执行此操作"));
}

QString validateIdentity(const QString &username, const QString &displayName)
{
    static const QRegularExpression usernamePattern(
        QStringLiteral("^[A-Za-z0-9_.-]{3,32}$"));

    if (!usernamePattern.match(username).hasMatch()) {
        return QStringLiteral("用户名需为 3-32 位字母、数字、点、横线或下划线");
    }
    if (displayName.isEmpty() || displayName.size() > 50) {
        return QStringLiteral("姓名不能为空且不能超过 50 个字符");
    }
    return {};
}

QString validatePassword(const QString &password, bool required)
{
    if (password.isEmpty()) {
        return required ? QStringLiteral("请输入初始密码") : QString();
    }
    if (password.size() < kMinimumPasswordLength
        || password.size() > kMaximumPasswordLength) {
        return QStringLiteral("密码长度需为 6-72 个字符");
    }
    return {};
}

ReaderAccount toReaderAccount(const AccountRecord &record)
{
    return {record.id, record.username, record.displayName, record.isActive};
}
} // namespace

ReaderAccountService::ReaderAccountService(IAccountRepository &repository,
                                           const PasswordHasher &passwordHasher,
                                           ActiveLoanChecker activeLoanChecker)
    : m_repository(repository)
    , m_passwordHasher(passwordHasher)
    , m_activeLoanChecker(std::move(activeLoanChecker))
{
}

ReaderListResult ReaderAccountService::listReaders(const UserSession &session,
                                                   const QString &keyword) const
{
    if (!hasAdminAccess(session)) {
        const auto result = unauthorizedResult();
        return {result.ok, result.error, result.message, {}};
    }

    const QString filter = keyword.trimmed();
    QList<ReaderAccount> readers;
    for (const auto &record : m_repository.listReaders()) {
        if (!filter.isEmpty()
            && !record.username.contains(filter, Qt::CaseInsensitive)
            && !record.displayName.contains(filter, Qt::CaseInsensitive)) {
            continue;
        }
        readers.append(toReaderAccount(record));
    }

    std::sort(readers.begin(), readers.end(), [](const ReaderAccount &left,
                                                  const ReaderAccount &right) {
        return left.username.compare(right.username, Qt::CaseInsensitive) < 0;
    });

    return {true, AccountError::None, {}, readers};
}

AccountOperationResult ReaderAccountService::createReader(const UserSession &session,
                                                          const QString &username,
                                                          const QString &displayName,
                                                          const QString &password)
{
    if (!hasAdminAccess(session)) {
        return unauthorizedResult();
    }

    const QString normalizedUsername = username.trimmed();
    const QString normalizedDisplayName = displayName.trimmed();
    if (const QString error = validateIdentity(normalizedUsername, normalizedDisplayName);
        !error.isEmpty()) {
        return AccountOperationResult::failure(AccountError::InvalidInput, error);
    }
    if (const QString error = validatePassword(password, true); !error.isEmpty()) {
        return AccountOperationResult::failure(AccountError::InvalidInput, error);
    }
    if (m_repository.findByUsername(normalizedUsername)) {
        return AccountOperationResult::failure(AccountError::UsernameTaken,
                                               QStringLiteral("该用户名已被使用"));
    }

    AccountRecord account;
    account.username = normalizedUsername;
    account.displayName = normalizedDisplayName;
    account.passwordHash = m_passwordHasher.hashPassword(password);
    account.role = UserRole::Reader;
    account.isActive = true;
    return m_repository.createReader(account);
}

AccountOperationResult ReaderAccountService::updateReader(const UserSession &session,
                                                          const ReaderUpdateInput &input)
{
    if (!hasAdminAccess(session)) {
        return unauthorizedResult();
    }

    const auto existing = m_repository.findById(input.id);
    if (!existing || existing->role != UserRole::Reader) {
        return AccountOperationResult::failure(AccountError::NotFound,
                                               QStringLiteral("未找到该读者账号"));
    }

    const QString normalizedUsername = input.username.trimmed();
    const QString normalizedDisplayName = input.displayName.trimmed();
    if (const QString error = validateIdentity(normalizedUsername, normalizedDisplayName);
        !error.isEmpty()) {
        return AccountOperationResult::failure(AccountError::InvalidInput, error);
    }
    if (const QString error = validatePassword(input.newPassword, false); !error.isEmpty()) {
        return AccountOperationResult::failure(AccountError::InvalidInput, error);
    }

    const auto sameUsername = m_repository.findByUsername(normalizedUsername);
    if (sameUsername && sameUsername->id != input.id) {
        return AccountOperationResult::failure(AccountError::UsernameTaken,
                                               QStringLiteral("该用户名已被使用"));
    }

    AccountRecord updated = *existing;
    updated.username = normalizedUsername;
    updated.displayName = normalizedDisplayName;
    const bool replacePassword = !input.newPassword.isEmpty();
    if (replacePassword) {
        updated.passwordHash = m_passwordHasher.hashPassword(input.newPassword);
    }
    return m_repository.updateReader(updated, replacePassword);
}

AccountOperationResult ReaderAccountService::setReaderActive(const UserSession &session,
                                                             int readerId,
                                                             bool isActive)
{
    if (!hasAdminAccess(session)) {
        return unauthorizedResult();
    }

    const auto existing = m_repository.findById(readerId);
    if (!existing || existing->role != UserRole::Reader) {
        return AccountOperationResult::failure(AccountError::NotFound,
                                               QStringLiteral("未找到该读者账号"));
    }
    if (existing->isActive == isActive) {
        return AccountOperationResult::success();
    }
    if (!isActive && m_activeLoanChecker && m_activeLoanChecker(readerId)) {
        return AccountOperationResult::failure(
            AccountError::ActiveLoans,
            QStringLiteral("该读者仍有未归还图书，归还后再停用账号"));
    }

    return m_repository.setReaderActive(readerId, isActive);
}
