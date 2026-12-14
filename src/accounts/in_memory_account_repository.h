#pragma once

#include "account_repository.h"

class InMemoryAccountRepository : public IAccountRepository
{
public:
    explicit InMemoryAccountRepository(const QList<AccountRecord> &initialAccounts = {});

    std::optional<AccountRecord> findByUsername(const QString &username) const override;
    std::optional<AccountRecord> findById(int id) const override;
    QList<AccountRecord> listReaders() const override;

    AccountOperationResult createReader(const AccountRecord &account) override;
    AccountOperationResult updateReader(const AccountRecord &account,
                                        bool replacePassword) override;
    AccountOperationResult setReaderActive(int id, bool isActive) override;

private:
    bool usernameExists(const QString &username, int ignoredId = 0) const;
    int nextId() const;

    QList<AccountRecord> m_accounts;
};
