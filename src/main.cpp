#include "app/main_window.h"
#include "accounts/auth_service.h"
#include "accounts/login_dialog.h"
#include "accounts/password_hasher.h"
#include "accounts/reader_account_service.h"
#include "accounts/sqlite_account_repository.h"
#include "app/library_database.h"
#include "catalog/book_service.h"
#include "circulation/circulation_service.h"

#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDir>
#include <QInputDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QPointer>
#include <QRegularExpression>
#include <QStandardPaths>

namespace {
bool initializeAdministrator(LibraryDatabase &database, const PasswordHasher &hasher)
{
    const auto title = QStringLiteral("创建初始管理员");
    const QRegularExpression validUsername(QStringLiteral("^[A-Za-z0-9_.-]{3,32}$"));
    bool accepted = false;
    QString username;
    do {
        username = QInputDialog::getText(
            nullptr, title, QStringLiteral("设置管理员用户名（3–32 位字母、数字、点、横线或下划线）"),
            QLineEdit::Normal, username, &accepted).trimmed();
        if (!accepted)
            return false;
    } while (!validUsername.match(username).hasMatch());

    for (;;) {
        const auto password = QInputDialog::getText(
            nullptr, title, QStringLiteral("设置管理员密码（6–72 个字符）"),
            QLineEdit::Password, {}, &accepted);
        if (!accepted)
            return false;
        if (password.size() < 6 || password.size() > 72)
            continue;
        const auto confirm = QInputDialog::getText(
            nullptr, title, QStringLiteral("再次输入管理员密码"),
            QLineEdit::Password, {}, &accepted);
        if (!accepted)
            return false;
        if (password != confirm) {
            QMessageBox::warning(nullptr, title, QStringLiteral("两次输入的密码不同，请重新设置。"));
            continue;
        }

        QString error;
        if (database.createInitialAdmin(username, hasher.hashPassword(password), &error))
            return true;
        QMessageBox::critical(nullptr, title, error);
        return false;
    }
}

QString applicationStyleSheet()
{
    return QStringLiteral(R"(
        QWidget {
            color: #2d3230;
            font-family: "Microsoft YaHei UI";
            font-size: 14px;
        }
        QMainWindow, QDialog {
            background: #f3eee4;
        }
        QFrame#TopBanner {
            background: #f8f4eb;
            border: none;
            border-bottom: 2px solid #94342f;
        }
        QLabel#LibraryTitle {
            color: #76241f;
            font-family: "STKaiti";
            font-size: 27px;
            font-weight: 700;
        }
        QLabel#LibrarySubtitle {
            color: #645e54;
            font-size: 10px;
            font-weight: 600;
        }
        QLabel#OpeningHours {
            color: #4d5955;
            background: #ebe7dc;
            border: 1px solid #ddd6c8;
            border-radius: 4px;
            padding: 7px 10px;
        }
        QFrame#LoginCard {
            background: #fbfaf6;
            border: 1px solid #d7cfbf;
            border-top: 4px solid #9b3731;
            border-radius: 6px;
        }
        QFrame#AccentBar {
            background: #9b3731;
            border: none;
            border-radius: 2px;
        }
        QLabel#LoginHeading {
            color: #283532;
            font-size: 25px;
            font-weight: 700;
        }
        QLabel#LoginCaption, QLabel#Subtitle {
            color: #6f746f;
            font-size: 14px;
        }
        QLabel#FieldLabel {
            color: #3d4743;
            font-weight: 600;
        }
        QLabel#PageTitle {
            color: #263a37;
            font-size: 25px;
            font-weight: 700;
        }
        QLabel#DialogTitle {
            color: #71302b;
            font-size: 20px;
            font-weight: 600;
        }
        QLabel#ErrorLabel {
            color: #b42318;
            background: #fff1f0;
            border: 1px solid #ffd1cc;
            border-radius: 5px;
            padding: 7px 9px;
        }
        QLabel#EmptyState {
            color: #7d827d;
            font-size: 15px;
        }
        QLabel#CurrentUserName {
            color: #36413e;
            font-size: 14px;
            font-weight: 600;
        }
        QLabel#RoleBadge {
            color: #782e29;
            background: #f1ded9;
            border: 1px solid #dfc1ba;
            border-radius: 4px;
            padding: 2px 7px;
        }
        QPushButton#HeaderLogoutButton {
            min-height: 32px;
            padding: 0 12px;
            color: #624b43;
            background: transparent;
            border: 1px solid #cfc5b5;
        }
        QPushButton#HeaderLinkButton {
            min-height: 30px;
            padding: 0 9px;
            color: #625e56;
            background: transparent;
            border: 1px solid #cec4b5;
            border-radius: 2px;
            font-size: 13px;
        }
        QPushButton#HeaderLinkButton:hover {
            color: #7f2f2a;
            background: #f0e8dc;
            border-color: #b9aa95;
        }
        QLineEdit {
            min-height: 40px;
            padding: 0 11px;
            background: #fffefb;
            border: 1px solid #cdc5b7;
            border-radius: 4px;
            selection-background-color: #b9ded7;
        }
        QLineEdit:focus {
            border: 1px solid #2d7c76;
        }
        QPushButton {
            min-height: 36px;
            padding: 0 16px;
            color: #35413e;
            background: #fffdf8;
            border: 1px solid #cfc7b9;
            border-radius: 4px;
        }
        QPushButton:hover {
            background: #f5f1e8;
            border-color: #b8ad9c;
        }
        QPushButton:pressed {
            background: #ebe4d8;
        }
        QPushButton:disabled {
            color: #a09e97;
            background: #efede7;
            border-color: #ddd8cd;
        }
        QPushButton[role="primary"] {
            color: #ffffff;
            background: #246a96;
            border: 1px solid #246a96;
            font-weight: 600;
        }
        QPushButton[role="primary"]:hover {
            background: #1d597e;
            border-color: #1d597e;
        }
        QFrame#NavigationPanel {
            background: #faf7ef;
            border: 1px solid #dfd7c9;
            border-bottom: none;
        }
        QLabel#NavigationTitle {
            color: #7e312c;
            background: transparent;
            border: none;
            border-bottom: 3px solid #a13d36;
            font-size: 16px;
            font-weight: 600;
        }
        QTabBar#ServiceTabs {
            background: transparent;
        }
        QTabBar#ServiceTabs::tab {
            min-height: 58px;
            padding: 0 26px;
            color: #8a3a34;
            background: transparent;
            border: none;
            font-size: 15px;
        }
        QTabBar#ServiceTabs::tab:hover {
            background: #f1e9df;
        }
        QTabBar#ServiceTabs::tab:selected {
            color: #ffffff;
            background: #a13d36;
            font-weight: 600;
        }
        QFrame#ContentShell {
            background: #fbfaf5;
            border: 1px solid #dfd7c9;
        }
        QStackedWidget#PageStack, QWidget#ContentPage {
            background: #fbfaf5;
        }
        QStackedWidget#SidebarStack {
            background: #f6f2e9;
        }
        QFrame#SectionSidebar {
            background: #f6f2e9;
            border: none;
            border-right: 1px solid #ddd5c8;
        }
        QLabel#SectionSidebarHeader {
            color: #ffffff;
            background: #a13d36;
            font-size: 16px;
            font-weight: 600;
        }
        QPushButton#SectionSidebarButton {
            min-height: 50px;
            padding: 0 18px;
            color: #8d332e;
            background: #fbf8f1;
            border: none;
            border-left: 4px solid #a13d36;
            text-align: left;
            font-weight: 600;
        }
        QPushButton#SectionSidebarAction {
            min-height: 44px;
            padding: 0 20px;
            color: #555851;
            background: transparent;
            border: none;
            border-bottom: 1px solid #e4ddd1;
            text-align: left;
        }
        QPushButton#SectionSidebarAction:hover {
            color: #84352f;
            background: #efe7dc;
        }
        QLabel#SectionFootnote {
            color: #948e84;
            font-size: 12px;
        }
        QWidget#ReaderManagementPage {
            background: #fbfaf5;
        }
        QFrame#PageRule {
            color: #e5ded1;
        }
        QTableView {
            background: #fffefa;
            alternate-background-color: #f8f5ee;
            border: 1px solid #ded7ca;
            border-radius: 3px;
            gridline-color: #e8e1d5;
            selection-background-color: #d8ebe5;
            selection-color: #243a36;
        }
        QTableView::item {
            padding: 0 10px;
        }
        QHeaderView::section {
            min-height: 38px;
            padding: 0 10px;
            color: #54544f;
            background: #efebe1;
            border: none;
            border-bottom: 1px solid #dcd4c6;
            font-weight: 600;
        }
        QFrame#QuickServices {
            background: rgba(34, 48, 46, 224);
            border: 1px solid #d4cabb;
            border-top: none;
        }
        QToolButton#QuickServiceButton {
            color: #f8f4eb;
            background: transparent;
            border: 1px solid transparent;
            border-radius: 4px;
            font-size: 12px;
        }
        QToolButton#QuickServiceButton:hover {
            background: rgba(255, 255, 255, 24);
            border-color: rgba(255, 255, 255, 62);
        }
        QToolButton#QuickServiceButton:pressed {
            background: rgba(0, 0, 0, 42);
        }
        QMessageBox {
            background: #f7f3ea;
        }
    )");
}

class ApplicationController
{
public:
    ApplicationController(AuthService &authService, ReaderAccountService &readerService,
                          CatalogService &catalogService, CirculationService &circulation)
        : m_authService(authService)
        , m_readerService(readerService)
        , m_catalogService(catalogService)
        , m_circulation(circulation)
    {
    }

    ~ApplicationController()
    {
        delete m_mainWindow.data();
        delete m_loginDialog.data();
    }

    void start()
    {
        showLogin();
    }

private:
    void showLogin()
    {
        auto *dialog = new LoginDialog(m_authService);
        m_loginDialog = dialog;
        dialog->setAttribute(Qt::WA_DeleteOnClose);

        QObject::connect(dialog, &QDialog::accepted, dialog, [this, dialog] {
            const UserSession session = dialog->session();
            showMainWindow(session);
        });
        QObject::connect(dialog, &QDialog::rejected, dialog, [] {
            QCoreApplication::quit();
        });
        dialog->show();
    }

    void showMainWindow(const UserSession &session)
    {
        auto *window = new MainWindow(session, m_readerService, m_catalogService, m_circulation);
        m_mainWindow = window;
        window->setAttribute(Qt::WA_DeleteOnClose);

        QObject::connect(window, &MainWindow::logoutRequested, window, [this, window] {
            window->hide();
            m_mainWindow = nullptr;
            showLogin();
            window->deleteLater();
        });
        window->show();
    }

    AuthService &m_authService;
    ReaderAccountService &m_readerService;
    CatalogService &m_catalogService;
    CirculationService &m_circulation;
    QPointer<QWidget> m_loginDialog;
    QPointer<QWidget> m_mainWindow;
};
} // namespace

int main(int argc, char *argv[])
{
    QApplication application(argc, argv);
    QApplication::setApplicationName(QStringLiteral("QtLibraryManagement"));
    QApplication::setOrganizationName(QStringLiteral("SoftwareEngineeringTraining"));
    QApplication::setStyle(QStringLiteral("Fusion"));
    application.setStyleSheet(applicationStyleSheet());

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Qt 图书馆管理系统"));
    parser.addHelpOption();
    const QCommandLineOption demoOption(QStringLiteral("demo"),
                                        QStringLiteral("使用独立的演示数据库"));
    const QCommandLineOption databaseOption(QStringLiteral("database"),
                                            QStringLiteral("指定 SQLite 数据库文件"),
                                            QStringLiteral("path"));
    parser.addOption(demoOption);
    parser.addOption(databaseOption);
    parser.process(application);

    const bool demo = parser.isSet(demoOption);
    QString databasePath = parser.value(databaseOption);
    if (!parser.isSet(databaseOption)) {
        const auto dataDirectory = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
        if (!dataDirectory.isEmpty()) {
            const auto filename = demo ? QStringLiteral("library-demo.sqlite3") : QStringLiteral("library.sqlite3");
            databasePath = QDir(dataDirectory).filePath(filename);
        }
    }
    const auto startupTitle = QStringLiteral("图书馆数据库");
    PasswordHasher passwordHasher;
    LibraryDatabase database;
    QString error;
    if (!database.open(databasePath, &error) || (demo && !database.seedDemo(passwordHasher, &error))) {
        QMessageBox::critical(nullptr, startupTitle, error);
        return 1;
    }
    if (!demo) {
        const auto hasUsers = database.hasUsers(&error);
        if (!hasUsers) {
            QMessageBox::critical(nullptr, startupTitle, error);
            return 1;
        }
        if (!*hasUsers && !initializeAdministrator(database, passwordHasher))
            return 0;
    }

    SqliteAccountRepository accountRepository(database.database());
    CatalogService catalogService(database.database());
    CirculationService circulation(database.database());
    ReaderAccountService readerService(accountRepository, passwordHasher, [&circulation](int readerId) {
        return circulation.hasOutstandingLoans(readerId);
    });
    AuthService authService(accountRepository, passwordHasher);

    ApplicationController controller(authService, readerService, catalogService, circulation);
    controller.start();
    return application.exec();
}
