#pragma once

#include "account_types.h"

class IAccountRepository;
class PasswordHasher;

class AuthService
{
public:
    AuthService(const IAccountRepository &repository, const PasswordHasher &passwordHasher);

    LoginResult login(const QString &username, const QString &password) const;

private:
    const IAccountRepository &m_repository;
    const PasswordHasher &m_passwordHasher;
};
