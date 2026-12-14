#include "account_types.h"

QString roleToString(UserRole role)
{
    return role == UserRole::Admin ? QStringLiteral("admin") : QStringLiteral("reader");
}

QString roleDisplayName(UserRole role)
{
    return role == UserRole::Admin ? QStringLiteral("管理员") : QStringLiteral("读者");
}

std::optional<UserRole> roleFromString(const QString &value)
{
    if (value == QStringLiteral("admin")) {
        return UserRole::Admin;
    }
    if (value == QStringLiteral("reader")) {
        return UserRole::Reader;
    }
    return std::nullopt;
}
