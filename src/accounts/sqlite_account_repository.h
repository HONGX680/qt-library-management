#pragma once

#include "account_repository.h"

#include <QSqlDatabase>

class SqliteAccountRepository final : public IAccountRepository
{
public:
    explicit SqliteAccountRepository(const QSqlDatabase &database);

    std::optional<AccountRecord> findByUsername(const QString &username) const override;
    std::optional<AccountRecord> findById(int id) const override;
    QList<AccountRecord> listReaders() const override;

    AccountOperationResult createReader(const AccountRecord &account) override;
    AccountOperationResult updateReader(const AccountRecord &account,
                                        bool replacePassword) override;
    AccountOperationResult setReaderActive(int id, bool isActive) override;

private:
    bool isReady() const;

    QSqlDatabase m_database;
};
