#pragma once

#include "account_types.h"

#include <QDialog>

class QLabel;
class QLineEdit;

class ReaderEditorDialog : public QDialog
{
public:
    enum class Mode {
        Create,
        Edit
    };

    explicit ReaderEditorDialog(Mode mode,
                                const ReaderAccount &reader = {},
                                QWidget *parent = nullptr);

    QString username() const;
    QString displayName() const;
    QString password() const;

protected:
    void accept() override;

private:
    Mode m_mode;
    QLineEdit *m_usernameEdit = nullptr;
    QLineEdit *m_displayNameEdit = nullptr;
    QLineEdit *m_passwordEdit = nullptr;
    QLineEdit *m_confirmPasswordEdit = nullptr;
    QLabel *m_errorLabel = nullptr;
};
