#pragma once

#include "catalog/loan_query.h"

#include <QSqlDatabase>

class CirculationService final : public ILoanQuery
{
public:
    explicit CirculationService(QSqlDatabase database);

    OperationResult borrowBook(const UserSession &session, int bookId);
    OperationResult returnBook(const UserSession &session, int loanId);
    LoanListResult listLoans(const UserSession &session) override;
    bool hasOutstandingLoans(int readerId) const;

private:
    QSqlDatabase m_database;
};
