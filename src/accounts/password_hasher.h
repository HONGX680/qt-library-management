#pragma once

#include <QString>

class PasswordHasher
{
public:
    explicit PasswordHasher(int iterations = 210000);

    QString hashPassword(const QString &password) const;
    bool verifyPassword(const QString &password, const QString &encodedHash) const;
    int iterations() const;

private:
    int m_iterations;
};
