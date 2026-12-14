#include "reader_editor_dialog.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

ReaderEditorDialog::ReaderEditorDialog(Mode mode,
                                       const ReaderAccount &reader,
                                       QWidget *parent)
    : QDialog(parent)
    , m_mode(mode)
{
    const bool isCreate = m_mode == Mode::Create;
    setWindowTitle(isCreate ? QStringLiteral("新增读者")
                            : QStringLiteral("编辑读者"));
    setWindowFlag(Qt::WindowContextHelpButtonHint, false);
    setMinimumWidth(440);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(28, 24, 28, 24);
    layout->setSpacing(16);

    auto *title = new QLabel(isCreate ? QStringLiteral("新增读者账号")
                                     : QStringLiteral("编辑读者信息"),
                             this);
    title->setObjectName(QStringLiteral("DialogTitle"));

    auto *form = new QFormLayout;
    form->setHorizontalSpacing(18);
    form->setVerticalSpacing(12);
    form->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);

    m_usernameEdit = new QLineEdit(this);
    m_usernameEdit->setPlaceholderText(QStringLiteral("字母、数字、点、横线或下划线"));
    m_displayNameEdit = new QLineEdit(this);
    m_displayNameEdit->setPlaceholderText(QStringLiteral("读者姓名"));
    m_passwordEdit = new QLineEdit(this);
    m_passwordEdit->setEchoMode(QLineEdit::Password);
    m_passwordEdit->setPlaceholderText(isCreate ? QStringLiteral("至少 6 个字符")
                                                : QStringLiteral("留空则不修改密码"));
    m_confirmPasswordEdit = new QLineEdit(this);
    m_confirmPasswordEdit->setEchoMode(QLineEdit::Password);
    m_confirmPasswordEdit->setPlaceholderText(QStringLiteral("再次输入密码"));

    m_usernameEdit->setText(reader.username);
    m_displayNameEdit->setText(reader.displayName);

    form->addRow(QStringLiteral("用户名"), m_usernameEdit);
    form->addRow(QStringLiteral("姓名"), m_displayNameEdit);
    form->addRow(isCreate ? QStringLiteral("初始密码")
                          : QStringLiteral("新密码"),
                 m_passwordEdit);
    form->addRow(QStringLiteral("确认密码"), m_confirmPasswordEdit);

    m_errorLabel = new QLabel(this);
    m_errorLabel->setObjectName(QStringLiteral("ErrorLabel"));
    m_errorLabel->setWordWrap(true);
    m_errorLabel->hide();

    auto *buttons =
        new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(QStringLiteral("保存"));
    buttons->button(QDialogButtonBox::Ok)->setProperty("role", QStringLiteral("primary"));
    buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("取消"));

    layout->addWidget(title);
    layout->addLayout(form);
    layout->addWidget(m_errorLabel);
    layout->addWidget(buttons);

    connect(buttons, &QDialogButtonBox::accepted, this, [this] { accept(); });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    m_usernameEdit->setFocus();
    m_usernameEdit->selectAll();
}

QString ReaderEditorDialog::username() const
{
    return m_usernameEdit->text().trimmed();
}

QString ReaderEditorDialog::displayName() const
{
    return m_displayNameEdit->text().trimmed();
}

QString ReaderEditorDialog::password() const
{
    return m_passwordEdit->text();
}

void ReaderEditorDialog::accept()
{
    m_errorLabel->hide();
    if (m_usernameEdit->text().trimmed().isEmpty()) {
        m_errorLabel->setText(QStringLiteral("请输入用户名"));
        m_errorLabel->show();
        return;
    }
    if (m_displayNameEdit->text().trimmed().isEmpty()) {
        m_errorLabel->setText(QStringLiteral("请输入姓名"));
        m_errorLabel->show();
        return;
    }

    const bool passwordRequired = m_mode == Mode::Create;
    if (passwordRequired && m_passwordEdit->text().isEmpty()) {
        m_errorLabel->setText(QStringLiteral("请输入初始密码"));
        m_errorLabel->show();
        return;
    }
    if (m_passwordEdit->text() != m_confirmPasswordEdit->text()) {
        m_errorLabel->setText(QStringLiteral("两次输入的密码不一致"));
        m_errorLabel->show();
        return;
    }

    QDialog::accept();
}
