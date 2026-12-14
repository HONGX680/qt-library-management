#pragma once

#include <QSqlDatabase>
#include <QString>

#include <optional>

class PasswordHasher;

class LibraryDatabase
{
public:
    LibraryDatabase() = default;
    ~LibraryDatabase();

    LibraryDatabase(const LibraryDatabase &) = delete;
    LibraryDatabase &operator=(const LibraryDatabase &) = delete;

    bool open(const QString &databasePath, QString *error);
    QSqlDatabase database() const;
    std::optional<bool> hasUsers(QString *error) const;
    bool createInitialAdmin(const QString &username, const QString &passwordHash, QString *error);
    bool seedDemo(const PasswordHasher &passwordHasher, QString *error);

private:
    void close();

    QString m_connectionName;
    QSqlDatabase m_database;
};
