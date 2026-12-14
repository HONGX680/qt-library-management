#pragma once

#include "accounts/account_types.h"

#include <QMainWindow>

class QTabBar;
class QStackedWidget;
class ReaderAccountService;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(const UserSession &session,
               ReaderAccountService &readerAccountService,
               QWidget *parent = nullptr);

signals:
    void logoutRequested();

private:
    UserSession m_session;
    QTabBar *m_navigation = nullptr;
    QStackedWidget *m_pages = nullptr;
};
