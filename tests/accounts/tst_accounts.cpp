#include "accounts/account_repository.h"
#include "accounts/auth_service.h"
#include "accounts/in_memory_account_repository.h"
#include "accounts/password_hasher.h"
#include "accounts/reader_account_service.h"
#include "accounts/sqlite_account_repository.h"

#include <QtTest>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

namespace {
AccountRecord makeAccount(int id,
                          const QString &username,
                          const QString &displayName,
                          UserRole role,
                          bool isActive,
                          const PasswordHasher &passwordHasher,
                          const QString &password)
{
    return {id,
            username,
            displayName,
            passwordHasher.hashPassword(password),
            role,
            isActive};
}
} // namespace

class AccountsTest : public QObject
{
    Q_OBJECT

private slots:
    void passwordHashRoundTrip();
    void loginFlow();
    void readerManagementPermissionsAndRules();
    void sqliteRepositoryIntegration();
};

void AccountsTest::passwordHashRoundTrip()
{
    const PasswordHasher hasher(2000);
    const QString encoded = hasher.hashPassword(QStringLiteral("Reader123"));

    QVERIFY(encoded.startsWith(QStringLiteral("pbkdf2_sha256$2000$")));
    QVERIFY(hasher.verifyPassword(QStringLiteral("Reader123"), encoded));
    QVERIFY(!hasher.verifyPassword(QStringLiteral("reader123"), encoded));
    QVERIFY(!hasher.verifyPassword(QStringLiteral("Reader123"),
                                   QStringLiteral("not-a-password-hash")));
}

void AccountsTest::loginFlow()
{
    const PasswordHasher hasher(2000);
    InMemoryAccountRepository repository({
        makeAccount(1, QStringLiteral("admin"), QStringLiteral("管理员"),
                    UserRole::Admin, true, hasher, QStringLiteral("Admin123")),
        makeAccount(2, QStringLiteral("disabled"), QStringLiteral("停用账号"),
                    UserRole::Reader, false, hasher, QStringLiteral("Reader123")),
    });
    const AuthService authService(repository, hasher);

    const LoginResult success =
        authService.login(QStringLiteral("admin"), QStringLiteral("Admin123"));
    QVERIFY(success.ok);
    QCOMPARE(success.session.userId, 1);
    QVERIFY(success.session.role == UserRole::Admin);
    QVERIFY(success.session.isValid());

    const LoginResult wrongPassword =
        authService.login(QStringLiteral("admin"), QStringLiteral("wrong"));
    QVERIFY(!wrongPassword.ok);
    QVERIFY(wrongPassword.error == AccountError::InvalidCredentials);

    const LoginResult missingFields = authService.login({}, {});
    QVERIFY(!missingFields.ok);
    QVERIFY(missingFields.error == AccountError::InvalidInput);

    const LoginResult disabled =
        authService.login(QStringLiteral("disabled"), QStringLiteral("Reader123"));
    QVERIFY(!disabled.ok);
    QVERIFY(disabled.error == AccountError::AccountDisabled);
}

void AccountsTest::readerManagementPermissionsAndRules()
{
    const PasswordHasher hasher(2000);
    InMemoryAccountRepository repository({
        makeAccount(1, QStringLiteral("admin"), QStringLiteral("管理员"),
                    UserRole::Admin, true, hasher, QStringLiteral("Admin123")),
        makeAccount(2, QStringLiteral("reader"), QStringLiteral("读者一"),
                    UserRole::Reader, true, hasher, QStringLiteral("Reader123")),
    });

    bool hasActiveLoan = false;
    ReaderAccountService service(repository, hasher, [&hasActiveLoan](int readerId) {
        return hasActiveLoan && readerId == 2;
    });

    UserSession adminSession;
    adminSession.userId = 1;
    adminSession.username = QStringLiteral("admin");
    adminSession.displayName = QStringLiteral("管理员");
    adminSession.role = UserRole::Admin;

    const ReaderListResult initial = service.listReaders(adminSession);
    QVERIFY(initial.ok);
    QCOMPARE(initial.readers.size(), 1);

    const AccountOperationResult created =
        service.createReader(adminSession, QStringLiteral("reader_two"),
                             QStringLiteral("读者二"), QStringLiteral("Reader456"));
    QVERIFY(created.ok);

    const auto createdRecord =
        repository.findByUsername(QStringLiteral("reader_two"));
    QVERIFY(createdRecord.has_value());
    QCOMPARE(createdRecord->role, UserRole::Reader);
    QVERIFY(createdRecord->isActive);

    const AccountOperationResult duplicate =
        service.createReader(adminSession, QStringLiteral("reader_two"),
                             QStringLiteral("重复读者"), QStringLiteral("Reader456"));
    QVERIFY(!duplicate.ok);
    QVERIFY(duplicate.error == AccountError::UsernameTaken);

    ReaderUpdateInput update;
    update.id = createdRecord->id;
    update.username = QStringLiteral("reader_two");
    update.displayName = QStringLiteral("读者二号");
    QVERIFY(service.updateReader(adminSession, update).ok);
    QCOMPARE(repository.findById(createdRecord->id)->displayName,
             QStringLiteral("读者二号"));

    hasActiveLoan = true;
    const AccountOperationResult blocked =
        service.setReaderActive(adminSession, 2, false);
    QVERIFY(!blocked.ok);
    QVERIFY(blocked.error == AccountError::ActiveLoans);

    hasActiveLoan = false;
    QVERIFY(service.setReaderActive(adminSession, 2, false).ok);
    QVERIFY(!repository.findById(2)->isActive);
    QVERIFY(service.setReaderActive(adminSession, 2, true).ok);
    QVERIFY(repository.findById(2)->isActive);

    UserSession readerSession = adminSession;
    readerSession.userId = 2;
    readerSession.role = UserRole::Reader;
    const ReaderListResult unauthorized = service.listReaders(readerSession);
    QVERIFY(!unauthorized.ok);
    QVERIFY(unauthorized.error == AccountError::Unauthorized);
}

void AccountsTest::sqliteRepositoryIntegration()
{
    const QString connectionName =
        QStringLiteral("accounts_test_%1")
            .arg(QUuid::createUuid().toString(QUuid::WithoutBraces));

    {
        QSqlDatabase database =
            QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
        database.setDatabaseName(QStringLiteral(":memory:"));
        QVERIFY2(database.open(), qPrintable(database.lastError().text()));

        QSqlQuery schema(database);
        QVERIFY2(
            schema.exec(QStringLiteral(
                "CREATE TABLE users ("
                "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                "username TEXT NOT NULL UNIQUE,"
                "display_name TEXT NOT NULL,"
                "password_hash TEXT NOT NULL,"
                "role TEXT NOT NULL CHECK (role IN ('admin', 'reader')),"
                "is_active INTEGER NOT NULL DEFAULT 1 "
                "CHECK (is_active IN (0, 1))"
                ")")),
            qPrintable(schema.lastError().text()));

        const PasswordHasher hasher(2000);
        QSqlQuery adminInsert(database);
        adminInsert.prepare(QStringLiteral(
            "INSERT INTO users "
            "(username, display_name, password_hash, role, is_active) "
            "VALUES (?, ?, ?, 'admin', 1)"));
        adminInsert.addBindValue(QStringLiteral("admin"));
        adminInsert.addBindValue(QStringLiteral("数据库管理员"));
        adminInsert.addBindValue(hasher.hashPassword(QStringLiteral("Admin123")));
        QVERIFY2(adminInsert.exec(), qPrintable(adminInsert.lastError().text()));

        SqliteAccountRepository repository(database);
        const AuthService authService(repository, hasher);
        const LoginResult login =
            authService.login(QStringLiteral("admin"), QStringLiteral("Admin123"));
        QVERIFY(login.ok);
        QCOMPARE(login.session.userId, 1);

        bool hasActiveLoan = false;
        ReaderAccountService readerService(repository, hasher,
                                           [&hasActiveLoan](int readerId) {
            return hasActiveLoan && readerId == 2;
        });
        const AccountOperationResult created =
            readerService.createReader(login.session, QStringLiteral("reader"),
                                       QStringLiteral("数据库读者"),
                                       QStringLiteral("Reader123"));
        QVERIFY(created.ok);

        const auto reader = repository.findByUsername(QStringLiteral("reader"));
        QVERIFY(reader.has_value());
        QCOMPARE(reader->id, 2);

        const AccountOperationResult duplicate =
            readerService.createReader(login.session, QStringLiteral("reader"),
                                       QStringLiteral("重复读者"),
                                       QStringLiteral("Reader123"));
        QVERIFY(!duplicate.ok);
        QVERIFY(duplicate.error == AccountError::UsernameTaken);

        const ReaderListResult readers = readerService.listReaders(login.session);
        QVERIFY(readers.ok);
        QCOMPARE(readers.readers.size(), 1);
        QCOMPARE(readers.readers.first().displayName, QStringLiteral("数据库读者"));

        ReaderUpdateInput update;
        update.id = reader->id;
        update.username = QStringLiteral("reader");
        update.displayName = QStringLiteral("数据库读者二号");
        update.newPassword = QStringLiteral("Reader456");
        QVERIFY(readerService.updateReader(login.session, update).ok);
        QVERIFY(authService
                    .login(QStringLiteral("reader"), QStringLiteral("Reader456"))
                    .ok);

        hasActiveLoan = true;
        const AccountOperationResult blocked =
            readerService.setReaderActive(login.session, reader->id, false);
        QVERIFY(!blocked.ok);
        QVERIFY(blocked.error == AccountError::ActiveLoans);

        hasActiveLoan = false;
        QVERIFY(readerService.setReaderActive(login.session, reader->id, false).ok);
        QVERIFY(!repository.findById(reader->id)->isActive);

        database.close();
    }

    QSqlDatabase::removeDatabase(connectionName);
}

QTEST_GUILESS_MAIN(AccountsTest)

#include "tst_accounts.moc"
