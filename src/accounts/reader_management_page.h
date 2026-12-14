#pragma once

#include "account_types.h"

#include <QWidget>

#include <optional>

class QLabel;
class QLineEdit;
class QPushButton;
class QTableView;
class ReaderAccountService;
class ReaderTableModel;

class ReaderManagementPage : public QWidget
{
public:
    ReaderManagementPage(ReaderAccountService &service,
                         const UserSession &session,
                         QWidget *parent = nullptr);

    void refresh();
    void openCreateReader();

private:
    std::optional<ReaderAccount> selectedReader() const;
    void createReader();
    void editSelectedReader();
    void toggleSelectedReader();
    void updateActionState();
    void showOperationError(const AccountOperationResult &result);

    ReaderAccountService &m_service;
    UserSession m_session;
    QLineEdit *m_searchEdit = nullptr;
    QTableView *m_table = nullptr;
    ReaderTableModel *m_model = nullptr;
    QPushButton *m_editButton = nullptr;
    QPushButton *m_toggleButton = nullptr;
    QLabel *m_countLabel = nullptr;
};
