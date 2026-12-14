#pragma once

#include "account_types.h"

#include <functional>

class IAccountRepository;
class PasswordHasher;

class ReaderAccountService
{
public:
    using ActiveLoanChecker = std::function<bool(int readerId)>;

    ReaderAccountService(IAccountRepository &repository,
                         const PasswordHasher &passwordHasher,
                         ActiveLoanChecker activeLoanChecker = {});

    ReaderListResult listReaders(const UserSession &session,
                                 const QString &keyword = QString()) const;
    AccountOperationResult createReader(const UserSession &session,
                                        const QString &username,
                                        const QString &displayName,
                                        const QString &password);
    AccountOperationResult updateReader(const UserSession &session,
                                        const ReaderUpdateInput &input);
    AccountOperationResult setReaderActive(const UserSession &session,
                                           int readerId,
                                           bool isActive);

private:
    IAccountRepository &m_repository;
    const PasswordHasher &m_passwordHasher;
    ActiveLoanChecker m_activeLoanChecker;
};
