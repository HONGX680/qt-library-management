#include "reader_service_adapter.h"

#include "catalog/book_service.h"
#include "circulation/circulation_service.h"

namespace {
UserSession toBusinessSession(const lib::UserSession &reader)
{
    if (!reader.isValid() || reader.role != lib::Role::Reader)
        return {};

    UserSession session;
    session.userId = reader.userId;
    session.username = reader.username;
    session.role = UserRole::Reader;
    session.displayName = reader.displayName;
    return session;
}

lib::ErrorCode readerErrorCode(BusinessError error)
{
    switch (error) {
    case BusinessError::None: return lib::ErrorCode::Ok;
    case BusinessError::NotAuthenticated:
    case BusinessError::PermissionDenied: return lib::ErrorCode::NoPermission;
    case BusinessError::AccountDisabled: return lib::ErrorCode::AccountInactive;
    case BusinessError::InvalidArgument: return lib::ErrorCode::InvalidArgument;
    case BusinessError::NotFound: return lib::ErrorCode::NotFound;
    case BusinessError::BookInactive: return lib::ErrorCode::BookInactive;
    case BusinessError::NoStock: return lib::ErrorCode::NoStock;
    case BusinessError::DuplicateLoan: return lib::ErrorCode::AlreadyBorrowed;
    case BusinessError::LoanNotOwned: return lib::ErrorCode::NotOwner;
    case BusinessError::AlreadyReturned: return lib::ErrorCode::AlreadyReturned;
    case BusinessError::DuplicateCode:
    case BusinessError::StockBelowBorrowed:
    case BusinessError::HasActiveLoans:
    case BusinessError::DatabaseError: return lib::ErrorCode::DbError;
    }
    return lib::ErrorCode::DbError;
}

lib::VoidResult readerOperationResult(const OperationResult &result)
{
    if (result.ok())
        return lib::makeVoidSuccess();
    return lib::makeVoidFailure(readerErrorCode(result.error), result.message);
}
} // namespace

ReaderServiceAdapter::ReaderServiceAdapter(CatalogService &catalog,
                                           CirculationService &circulation)
    : m_catalog(catalog), m_circulation(circulation)
{
}

lib::UserSession ReaderServiceAdapter::readerSession(const UserSession &session)
{
    if (!session.isValid() || !session.isReader())
        return {};

    lib::UserSession reader;
    reader.userId = session.userId;
    reader.username = session.username;
    reader.displayName = session.displayName;
    return reader;
}

lib::Result<QList<lib::BookInfo>>
ReaderServiceAdapter::searchBooks(const lib::UserSession &session, const QString &keyword)
{
    const auto result = m_catalog.searchBooks(toBusinessSession(session), keyword);
    if (!result.ok())
        return lib::Result<QList<lib::BookInfo>>::failure(readerErrorCode(result.error),
                                                        result.message);

    QList<lib::BookInfo> books;
    books.reserve(result.books.size());
    for (const BookRecord &book : result.books) {
        books.append(lib::BookInfo{book.id, book.code, book.title, book.author,
                                  book.totalCount, book.availableCount, book.isActive});
    }
    return lib::Result<QList<lib::BookInfo>>::success(std::move(books));
}

lib::VoidResult ReaderServiceAdapter::borrowBook(const lib::UserSession &session, int bookId)
{
    return readerOperationResult(m_circulation.borrowBook(toBusinessSession(session), bookId));
}

lib::VoidResult ReaderServiceAdapter::returnBook(const lib::UserSession &session, int loanId)
{
    return readerOperationResult(m_circulation.returnBook(toBusinessSession(session), loanId));
}

lib::Result<QList<lib::LoanInfo>> ReaderServiceAdapter::listLoans(const lib::UserSession &session)
{
    const auto result = m_circulation.listLoans(toBusinessSession(session));
    if (!result.ok())
        return lib::Result<QList<lib::LoanInfo>>::failure(readerErrorCode(result.error),
                                                        result.message);

    QList<lib::LoanInfo> loans;
    loans.reserve(result.loans.size());
    for (const LoanRecord &loan : result.loans) {
        loans.append(lib::LoanInfo{
            loan.id, loan.bookId, loan.bookCode, loan.bookTitle,
            QDateTime::fromString(loan.borrowedAt, Qt::ISODate).toLocalTime(),
            QDateTime::fromString(loan.returnedAt, Qt::ISODate).toLocalTime()
        });
    }
    return lib::Result<QList<lib::LoanInfo>>::success(std::move(loans));
}
