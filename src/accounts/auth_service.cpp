#include "auth_service.h"

#include "account_repository.h"
#include "password_hasher.h"

AuthService::AuthService(const IAccountRepository &repository,
                         const PasswordHasher &passwordHasher)
    : m_repository(repository)
    , m_passwordHasher(passwordHasher)
{
}

LoginResult AuthService::login(const QString &username, const QString &password) const
{
    const QString normalizedUsername = username.trimmed();
    if (normalizedUsername.isEmpty() || password.isEmpty()) {
        return {false,
                {},
                AccountError::InvalidInput,
                QStringLiteral("请输入用户名和密码")};
    }

    const auto account = m_repository.findByUsername(normalizedUsername);
    if (!account || !m_passwordHasher.verifyPassword(password, account->passwordHash)) {
        return {false,
                {},
                AccountError::InvalidCredentials,
                QStringLiteral("用户名或密码不正确")};
    }

    if (!account->isActive) {
        return {false,
                {},
                AccountError::AccountDisabled,
                QStringLiteral("该账号已停用，请联系管理员")};
    }

    UserSession session;
    session.userId = account->id;
    session.username = account->username;
    session.displayName = account->displayName;
    session.role = account->role;

    return {true, session, AccountError::None, {}};
}
