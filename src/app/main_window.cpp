#include "main_window.h"

#include "accounts/reader_account_service.h"
#include "accounts/reader_management_page.h"
#include "catalog/admin_catalog_page.h"
#include "catalog/admin_loan_page.h"
#include "circulation/circulation_service.h"
#include "image_backdrop_widget.h"
#include "library_brand_widget.h"
#include "reader/myloanspage.h"
#include "reader/searchbookpage.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSizePolicy>
#include <QStackedWidget>
#include <QStyle>
#include <QTabBar>
#include <QToolButton>
#include <QVBoxLayout>

namespace {
QWidget *makeContentPage(const QString &title, QWidget *content, QWidget *parent)
{
    auto *page = new QWidget(parent);
    page->setObjectName(QStringLiteral("ContentPage"));
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(32, 28, 32, 28);
    layout->setSpacing(18);

    auto *titleLabel = new QLabel(title, page);
    titleLabel->setObjectName(QStringLiteral("PageTitle"));

    auto *rule = new QFrame(page);
    rule->setObjectName(QStringLiteral("PageRule"));
    rule->setFrameShape(QFrame::HLine);

    layout->addWidget(titleLabel);
    layout->addWidget(rule);
    layout->addWidget(content, 1);
    return page;
}

QFrame *makeSectionSidebar(const QString &heading,
                           const QString &activeItem,
                           QWidget *parent)
{
    auto *panel = new QFrame(parent);
    panel->setObjectName(QStringLiteral("SectionSidebar"));
    panel->setFixedWidth(208);

    auto *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(0, 0, 0, 18);
    layout->setSpacing(0);

    auto *header = new QLabel(heading, panel);
    header->setObjectName(QStringLiteral("SectionSidebarHeader"));
    header->setAlignment(Qt::AlignCenter);
    header->setFixedHeight(58);

    auto *activeButton = new QPushButton(activeItem, panel);
    activeButton->setObjectName(QStringLiteral("SectionSidebarButton"));
    activeButton->setCheckable(true);
    activeButton->setAutoExclusive(true);
    activeButton->setChecked(true);

    auto *footnote = new QLabel(QStringLiteral("馆藏与读者服务"), panel);
    footnote->setObjectName(QStringLiteral("SectionFootnote"));
    footnote->setAlignment(Qt::AlignCenter);

    layout->addWidget(header);
    layout->addWidget(activeButton);
    layout->addStretch();
    layout->addWidget(footnote);
    return panel;
}

QFrame *makeReaderSidebar(ReaderManagementPage *readerPage, QWidget *parent)
{
    auto *panel = new QFrame(parent);
    panel->setObjectName(QStringLiteral("SectionSidebar"));
    panel->setFixedWidth(208);

    auto *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(0, 0, 0, 18);
    layout->setSpacing(0);

    auto *header = new QLabel(QStringLiteral("读者服务"), panel);
    header->setObjectName(QStringLiteral("SectionSidebarHeader"));
    header->setAlignment(Qt::AlignCenter);
    header->setFixedHeight(58);

    auto *accountButton = new QPushButton(QStringLiteral("读者账号"), panel);
    accountButton->setObjectName(QStringLiteral("SectionSidebarButton"));
    accountButton->setCheckable(true);
    accountButton->setAutoExclusive(true);
    accountButton->setChecked(true);

    auto *createButton = new QPushButton(QStringLiteral("新增读者"), panel);
    createButton->setObjectName(QStringLiteral("SectionSidebarAction"));
    auto *refreshButton = new QPushButton(QStringLiteral("刷新列表"), panel);
    refreshButton->setObjectName(QStringLiteral("SectionSidebarAction"));

    auto *footnote = new QLabel(QStringLiteral("管理员专属"), panel);
    footnote->setObjectName(QStringLiteral("SectionFootnote"));
    footnote->setAlignment(Qt::AlignCenter);

    layout->addWidget(header);
    layout->addWidget(accountButton);
    layout->addWidget(createButton);
    layout->addWidget(refreshButton);
    layout->addStretch();
    layout->addWidget(footnote);

    QObject::connect(createButton, &QPushButton::clicked, readerPage,
                     &ReaderManagementPage::openCreateReader);
    QObject::connect(refreshButton, &QPushButton::clicked, readerPage,
                     &ReaderManagementPage::refresh);
    return panel;
}

QWidget *makeHeaderUserArea(const UserSession &session, QWidget *parent)
{
    auto *area = new QWidget(parent);
    auto *layout = new QHBoxLayout(area);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(12);

    auto *identityLayout = new QVBoxLayout;
    identityLayout->setContentsMargins(0, 0, 0, 0);
    identityLayout->setSpacing(2);
    auto *name = new QLabel(session.displayName, area);
    name->setObjectName(QStringLiteral("CurrentUserName"));
    name->setAlignment(Qt::AlignRight);
    auto *role = new QLabel(roleDisplayName(session.role), area);
    role->setObjectName(QStringLiteral("RoleBadge"));
    role->setAlignment(Qt::AlignCenter);

    identityLayout->addWidget(name);
    identityLayout->addWidget(role, 0, Qt::AlignRight);
    layout->addLayout(identityLayout);

    auto *logoutButton = new QPushButton(QStringLiteral("退出"), area);
    logoutButton->setObjectName(QStringLiteral("HeaderLogoutButton"));
    layout->addWidget(logoutButton);
    return area;
}
} // namespace

MainWindow::MainWindow(const UserSession &session,
                       ReaderAccountService &readerAccountService,
                       CatalogService &catalogService,
                       CirculationService &circulationService,
                       QWidget *parent)
    : QMainWindow(parent)
    , m_readerService(catalogService, circulationService)
{
    setWindowTitle(QStringLiteral("图书管理系统 - %1")
                       .arg(session.isAdmin() ? QStringLiteral("馆员工作台")
                                              : QStringLiteral("读者服务")));
    setMinimumSize(1120, 720);
    resize(1380, 840);

    auto *central = new QWidget(this);
    auto *rootLayout = new QVBoxLayout(central);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    auto *header = new QFrame(central);
    header->setObjectName(QStringLiteral("TopBanner"));
    header->setFixedHeight(92);
    auto *headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(30, 14, 30, 14);
    headerLayout->setSpacing(16);

    auto *brand = new LibraryBrandWidget(header);
    brand->setMinimumWidth(310);
    headerLayout->addWidget(brand);

    const QStringList headerLinkLabels =
        session.isAdmin()
            ? QStringList{QStringLiteral("读者服务"), QStringLiteral("馆藏资源"),
                          QStringLiteral("借阅服务")}
            : QStringList{QStringLiteral("馆藏查询"), QStringLiteral("我的借阅")};
    QList<QPushButton *> headerLinkButtons;
    auto *headerLinksLayout = new QHBoxLayout;
    headerLinksLayout->setContentsMargins(0, 0, 0, 0);
    headerLinksLayout->setSpacing(6);
    for (const auto &label : headerLinkLabels) {
        auto *button = new QPushButton(label, header);
        button->setObjectName(QStringLiteral("HeaderLinkButton"));
        headerLinksLayout->addWidget(button);
        headerLinkButtons.append(button);
    }
    headerLayout->addLayout(headerLinksLayout);
    headerLayout->addStretch();

    auto *openingHours =
        new QLabel(QStringLiteral("开放时间  周一至周日  7:30 - 22:30"), header);
    openingHours->setObjectName(QStringLiteral("OpeningHours"));
    headerLayout->addWidget(openingHours);
    headerLayout->addWidget(makeHeaderUserArea(session, header));

    auto *backdrop =
        new ImageBackdropWidget(QStringLiteral(":/images/login-background.png"), central);
    auto *backdropLayout = new QVBoxLayout(backdrop);
    backdropLayout->setContentsMargins(34, 22, 34, 28);
    backdropLayout->setSpacing(0);

    auto *centerRow = new QHBoxLayout;
    centerRow->setContentsMargins(0, 0, 0, 0);
    centerRow->setSpacing(0);
    centerRow->addStretch(1);

    auto *workspace = new QWidget(backdrop);
    workspace->setObjectName(QStringLiteral("Workspace"));
    workspace->setMaximumWidth(1120);
    workspace->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    auto *workspaceLayout = new QVBoxLayout(workspace);
    workspaceLayout->setContentsMargins(0, 0, 0, 0);
    workspaceLayout->setSpacing(0);

    auto *navigationPanel = new QFrame(workspace);
    navigationPanel->setObjectName(QStringLiteral("NavigationPanel"));
    navigationPanel->setFixedHeight(58);
    auto *navigationLayout = new QHBoxLayout(navigationPanel);
    navigationLayout->setContentsMargins(0, 0, 18, 0);
    navigationLayout->setSpacing(0);

    auto *navigationTitle = new QLabel(QStringLiteral("馆藏服务"), navigationPanel);
    navigationTitle->setObjectName(QStringLiteral("NavigationTitle"));
    navigationTitle->setAlignment(Qt::AlignCenter);
    navigationTitle->setFixedWidth(142);

    m_navigation = new QTabBar(navigationPanel);
    m_navigation->setObjectName(QStringLiteral("ServiceTabs"));
    m_navigation->setDrawBase(false);
    m_navigation->setExpanding(false);
    m_navigation->setElideMode(Qt::ElideNone);

    navigationLayout->addWidget(navigationTitle);
    navigationLayout->addWidget(m_navigation, 1);

    auto *contentShell = new QFrame(workspace);
    contentShell->setObjectName(QStringLiteral("ContentShell"));
    auto *bodyLayout = new QHBoxLayout(contentShell);
    bodyLayout->setContentsMargins(0, 0, 0, 0);
    bodyLayout->setSpacing(0);

    auto *sidebarStack = new QStackedWidget(contentShell);
    sidebarStack->setObjectName(QStringLiteral("SidebarStack"));
    sidebarStack->setFixedWidth(208);

    m_pages = new QStackedWidget(contentShell);
    m_pages->setObjectName(QStringLiteral("PageStack"));

    bodyLayout->addWidget(sidebarStack);
    bodyLayout->addWidget(m_pages, 1);

    workspaceLayout->addWidget(navigationPanel);
    workspaceLayout->addWidget(contentShell, 1);

    centerRow->addWidget(workspace, 20);
    centerRow->addStretch(1);
    backdropLayout->addLayout(centerRow, 1);

    rootLayout->addWidget(header);
    rootLayout->addWidget(backdrop, 1);
    setCentralWidget(central);

    if (session.isAdmin()) {
        m_navigation->addTab(QStringLiteral("读者管理"));
        auto *readerPage =
            new ReaderManagementPage(readerAccountService, session, m_pages);
        m_pages->addWidget(readerPage);
        sidebarStack->addWidget(makeReaderSidebar(readerPage, sidebarStack));

        m_navigation->addTab(QStringLiteral("图书管理"));
        auto *catalogPage = new AdminCatalogPage(&catalogService, session, m_pages);
        auto *catalogSection = makeContentPage(QStringLiteral("图书管理"), catalogPage, m_pages);
        m_pages->addWidget(catalogSection);
        sidebarStack->addWidget(makeSectionSidebar(QStringLiteral("馆藏资源"),
                                                   QStringLiteral("图书列表"),
                                                   sidebarStack));

        m_navigation->addTab(QStringLiteral("借阅记录"));
        auto *loanPage = new AdminLoanPage(&circulationService, session, m_pages);
        auto *loanSection = makeContentPage(QStringLiteral("借阅记录"), loanPage, m_pages);
        m_pages->addWidget(loanSection);
        sidebarStack->addWidget(makeSectionSidebar(QStringLiteral("借阅服务"),
                                                   QStringLiteral("借阅记录"),
                                                   sidebarStack));
        connect(m_pages, &QStackedWidget::currentChanged, this,
                [this, readerPage, catalogPage, catalogSection, loanPage, loanSection](int index) {
                    QWidget *page = m_pages->widget(index);
                    if (page == readerPage)
                        readerPage->refresh();
                    else if (page == catalogSection)
                        catalogPage->refresh();
                    else if (page == loanSection)
                        loanPage->refresh();
                });
    } else {
        const auto readerSession = ReaderServiceAdapter::readerSession(session);
        m_navigation->addTab(QStringLiteral("图书查询"));
        auto *searchPage = new SearchBookPage(&m_readerService, readerSession, m_pages);
        auto *searchSection = makeContentPage(QStringLiteral("图书查询"), searchPage, m_pages);
        m_pages->addWidget(searchSection);
        sidebarStack->addWidget(makeSectionSidebar(QStringLiteral("馆藏查询"),
                                                   QStringLiteral("图书检索"),
                                                   sidebarStack));

        m_navigation->addTab(QStringLiteral("我的借阅"));
        auto *loanPage = new MyLoansPage(&m_readerService, readerSession, m_pages);
        auto *loanSection = makeContentPage(QStringLiteral("我的借阅"), loanPage, m_pages);
        m_pages->addWidget(loanSection);
        sidebarStack->addWidget(makeSectionSidebar(QStringLiteral("借阅服务"),
                                                   QStringLiteral("我的借阅"),
                                                   sidebarStack));
        const auto refreshReaderPages = [searchPage, loanPage] {
            searchPage->reload();
            loanPage->reload();
        };
        connect(searchPage, &SearchBookPage::libraryDataChanged, this, refreshReaderPages);
        connect(loanPage, &MyLoansPage::libraryDataChanged, this, refreshReaderPages);
        connect(m_pages, &QStackedWidget::currentChanged, this,
                [this, searchPage, searchSection, loanPage, loanSection](int index) {
                    QWidget *page = m_pages->widget(index);
                    if (page == searchSection)
                        searchPage->reload();
                    else if (page == loanSection)
                        loanPage->reload();
                });
    }

    m_navigation->setCurrentIndex(0);
    m_pages->setCurrentIndex(0);
    sidebarStack->setCurrentIndex(0);

    auto *quickBar = new QFrame(workspace);
    quickBar->setObjectName(QStringLiteral("QuickServices"));
    quickBar->setFixedHeight(78);
    auto *quickLayout = new QHBoxLayout(quickBar);
    quickLayout->setContentsMargins(18, 6, 18, 6);
    quickLayout->setSpacing(10);
    quickLayout->addStretch();

    const QStringList quickLabels =
        session.isAdmin()
            ? QStringList{QStringLiteral("读者管理"), QStringLiteral("图书管理"),
                          QStringLiteral("借阅记录")}
            : QStringList{QStringLiteral("图书查询"), QStringLiteral("我的借阅")};
    const QList<QStyle::StandardPixmap> quickIcons =
        session.isAdmin()
            ? QList<QStyle::StandardPixmap>{QStyle::SP_FileDialogListView,
                                            QStyle::SP_FileDialogDetailedView,
                                            QStyle::SP_FileDialogContentsView}
            : QList<QStyle::StandardPixmap>{QStyle::SP_FileDialogContentsView,
                                            QStyle::SP_FileDialogDetailedView};

    for (int index = 0; index < quickLabels.size(); ++index) {
        auto *button = new QToolButton(quickBar);
        button->setObjectName(QStringLiteral("QuickServiceButton"));
        button->setText(quickLabels.at(index));
        button->setIcon(style()->standardIcon(quickIcons.at(index)));
        button->setIconSize(QSize(25, 25));
        button->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        button->setFixedSize(104, 64);
        connect(button, &QToolButton::clicked, this, [this, index] {
            m_navigation->setCurrentIndex(index);
        });
        quickLayout->addWidget(button);
    }

    auto *quickLogout = new QToolButton(quickBar);
    quickLogout->setObjectName(QStringLiteral("QuickServiceButton"));
    quickLogout->setText(QStringLiteral("退出登录"));
    quickLogout->setIcon(style()->standardIcon(QStyle::SP_DialogCloseButton));
    quickLogout->setIconSize(QSize(25, 25));
    quickLogout->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    quickLogout->setFixedSize(104, 64);
    connect(quickLogout, &QToolButton::clicked, this, &MainWindow::logoutRequested);
    quickLayout->addWidget(quickLogout);
    quickLayout->addStretch();
    workspaceLayout->addWidget(quickBar);

    auto *logoutButton =
        header->findChild<QPushButton *>(QStringLiteral("HeaderLogoutButton"));
    connect(m_navigation, &QTabBar::currentChanged, this,
            [this, sidebarStack](int index) {
                m_pages->setCurrentIndex(index);
                sidebarStack->setCurrentIndex(index);
            });
    for (int index = 0; index < headerLinkButtons.size(); ++index) {
        connect(headerLinkButtons.at(index), &QPushButton::clicked, this,
                [this, index] { m_navigation->setCurrentIndex(index); });
    }
    connect(logoutButton, &QPushButton::clicked, this, &MainWindow::logoutRequested);
}
