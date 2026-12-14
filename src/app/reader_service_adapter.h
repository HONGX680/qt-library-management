#pragma once

#include "common/session.h"
#include "reader/readerservice.h"

class CatalogService;
class CirculationService;

class ReaderServiceAdapter final : public ReaderService
{
public:
    ReaderServiceAdapter(CatalogService &catalog, CirculationService &circulation);

    static lib::UserSession readerSession(const UserSession &session);

    lib::Result<QList<lib::BookInfo>>
    searchBooks(const lib::UserSession &session, const QString &keyword) override;
    lib::VoidResult borrowBook(const lib::UserSession &session, int bookId) override;
    lib::VoidResult returnBook(const lib::UserSession &session, int loanId) override;
    lib::Result<QList<lib::LoanInfo>> listLoans(const lib::UserSession &session) override;

private:
    CatalogService &m_catalog;
    CirculationService &m_circulation;
};
