#pragma once

#include "accounts/account_types.h"
#include "reader_service_adapter.h"

#include <QMainWindow>

class QTabBar;
class QStackedWidget;
class CatalogService;
class CirculationService;
class ReaderAccountService;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(const UserSession &session,
               ReaderAccountService &readerAccountService,
               CatalogService &catalogService,
               CirculationService &circulationService,
               QWidget *parent = nullptr);

signals:
    void logoutRequested();

private:
    ReaderServiceAdapter m_readerService;
    QTabBar *m_navigation = nullptr;
    QStackedWidget *m_pages = nullptr;
};
