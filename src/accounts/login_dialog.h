#pragma once

#include "account_types.h"

#include <QDialog>

class AuthService;
class QLabel;
class QLineEdit;
class QPushButton;
class QShowEvent;

class LoginDialog : public QDialog
{
public:
    explicit LoginDialog(AuthService &authService, QWidget *parent = nullptr);

    UserSession session() const;

protected:
    void showEvent(QShowEvent *event) override;

private:
    void submit();
    void showError(const QString &message);

    AuthService &m_authService;
    QLineEdit *m_usernameEdit = nullptr;
    QLineEdit *m_passwordEdit = nullptr;
    QLabel *m_errorLabel = nullptr;
    QPushButton *m_loginButton = nullptr;
    UserSession m_session;
};
