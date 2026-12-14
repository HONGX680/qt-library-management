#include "password_hasher.h"

#include <QCryptographicHash>
#include <QPasswordDigestor>
#include <QRandomGenerator>
#include <QStringList>

namespace {
constexpr int kSaltLength = 16;
constexpr int kHashLength = 32;

QByteArray deriveKey(const QString &password,
                     const QByteArray &salt,
                     int iterations,
                     int outputLength)
{
    return QPasswordDigestor::deriveKeyPbkdf2(QCryptographicHash::Sha256,
                                              password.toUtf8(),
                                              salt,
                                              iterations,
                                              outputLength);
}

bool constantTimeEquals(const QByteArray &left, const QByteArray &right)
{
    if (left.size() != right.size()) {
        return false;
    }

    unsigned char difference = 0;
    for (int index = 0; index < left.size(); ++index) {
        difference |= static_cast<unsigned char>(left.at(index))
                      ^ static_cast<unsigned char>(right.at(index));
    }
    return difference == 0;
}
} // namespace

PasswordHasher::PasswordHasher(int iterations)
    : m_iterations(iterations > 0 ? iterations : 210000)
{
}

QString PasswordHasher::hashPassword(const QString &password) const
{
    QByteArray salt(kSaltLength, '\0');
    auto *generator = QRandomGenerator::system();
    for (int index = 0; index < salt.size(); ++index) {
        salt[index] = static_cast<char>(generator->bounded(256));
    }

    const QByteArray digest = deriveKey(password, salt, m_iterations, kHashLength);
    return QStringLiteral("pbkdf2_sha256$%1$%2$%3")
        .arg(m_iterations)
        .arg(QString::fromLatin1(salt.toBase64()))
        .arg(QString::fromLatin1(digest.toBase64()));
}

bool PasswordHasher::verifyPassword(const QString &password, const QString &encodedHash) const
{
    const QStringList parts = encodedHash.split(QLatin1Char('$'));
    if (parts.size() != 4 || parts.at(0) != QStringLiteral("pbkdf2_sha256")) {
        return false;
    }

    bool iterationsValid = false;
    const int storedIterations = parts.at(1).toInt(&iterationsValid);
    if (!iterationsValid || storedIterations <= 0) {
        return false;
    }

    const QByteArray salt = QByteArray::fromBase64(parts.at(2).toLatin1());
    const QByteArray expected = QByteArray::fromBase64(parts.at(3).toLatin1());
    if (salt.isEmpty() || expected.isEmpty()) {
        return false;
    }

    const QByteArray actual =
        deriveKey(password, salt, storedIterations, static_cast<int>(expected.size()));
    return constantTimeEquals(actual, expected);
}

int PasswordHasher::iterations() const
{
    return m_iterations;
}
