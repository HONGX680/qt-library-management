#include "catalog/admin_catalog_page.h"

#include "catalog/book_dialog.h"
#include "catalog/book_service.h"

#include <QCheckBox>
#include <QColor>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

namespace {

QTableWidgetItem *readOnlyItem(const QString &text, int alignment = Qt::AlignLeft | Qt::AlignVCenter)
{
    auto *item = new QTableWidgetItem(text);
    item->setTextAlignment(alignment);
    item->setFlags(item->flags() & ~Qt::ItemIsEditable);
    return item;
}

} // namespace

AdminCatalogPage::AdminCatalogPage(CatalogService *service, const UserSession &session, QWidget *parent)
    : QWidget(parent)
    , m_service(service)
    , m_session(session)
{
    setObjectName(QStringLiteral("adminCatalogPage"));

    m_keyword = new QLineEdit(this);
    m_keyword->setObjectName(QStringLiteral("searchEdit"));
    m_keyword->setPlaceholderText(QStringLiteral("按书名、作者或图书编号搜索"));
    m_keyword->setClearButtonEnabled(true);

    auto *searchButton = new QPushButton(QStringLiteral("搜索"), this);
    searchButton->setObjectName(QStringLiteral("searchButton"));

    m_showInactive = new QCheckBox(QStringLiteral("显示已下架"), this);
    m_showInactive->setObjectName(QStringLiteral("showInactiveCheck"));

    auto *filterRow = new QHBoxLayout;
    filterRow->addWidget(new QLabel(QStringLiteral("关键字"), this));
    filterRow->addWidget(m_keyword, 1);
    filterRow->addWidget(searchButton);
    filterRow->addWidget(m_showInactive);
    filterRow->addStretch();

    m_table = new QTableWidget(0, 7, this);
    m_table->setObjectName(QStringLiteral("bookTable"));
    m_table->setHorizontalHeaderLabels({QStringLiteral("编号"),
                                        QStringLiteral("书名"),
                                        QStringLiteral("作者"),
                                        QStringLiteral("馆藏"),
                                        QStringLiteral("可借"),
                                        QStringLiteral("借出"),
                                        QStringLiteral("状态")});
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_table->verticalHeader()->setVisible(false);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setAlternatingRowColors(true);

    auto *addButton = new QPushButton(QStringLiteral("新增图书"), this);
    addButton->setObjectName(QStringLiteral("addButton"));

    m_editButton = new QPushButton(QStringLiteral("编辑"), this);
    m_editButton->setObjectName(QStringLiteral("editButton"));

    m_deactivateButton = new QPushButton(QStringLiteral("下架"), this);
    m_deactivateButton->setObjectName(QStringLiteral("deactivateButton"));

    m_reactivateButton = new QPushButton(QStringLiteral("恢复上架"), this);
    m_reactivateButton->setObjectName(QStringLiteral("reactivateButton"));

    auto *buttonRow = new QHBoxLayout;
    buttonRow->addWidget(addButton);
    buttonRow->addWidget(m_editButton);
    buttonRow->addWidget(m_deactivateButton);
    buttonRow->addWidget(m_reactivateButton);
    buttonRow->addStretch();

    m_hint = new QLabel(this);
    m_hint->setObjectName(QStringLiteral("statusLabel"));
    m_hint->setWordWrap(true);
    m_hint->setStyleSheet(QStringLiteral("color: #555;"));

    m_stats = new QLabel(this);
    m_stats->setObjectName(QStringLiteral("statsLabel"));
    m_stats->setWordWrap(true);
    m_stats->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_stats->setStyleSheet(QStringLiteral("color: #222; font-weight: bold;"));

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(filterRow);
    layout->addWidget(m_stats);
    layout->addWidget(m_table, 1);
    layout->addLayout(buttonRow);
    layout->addWidget(m_hint);

    connect(searchButton, &QPushButton::clicked, this, &AdminCatalogPage::onSearch);
    connect(m_keyword, &QLineEdit::returnPressed, this, &AdminCatalogPage::onSearch);
    connect(m_showInactive, &QCheckBox::toggled, this, &AdminCatalogPage::onSearch);
    connect(addButton, &QPushButton::clicked, this, &AdminCatalogPage::onAddBook);
    connect(m_editButton, &QPushButton::clicked, this, &AdminCatalogPage::onEditBook);
    connect(m_deactivateButton, &QPushButton::clicked, this, &AdminCatalogPage::onDeactivate);
    connect(m_reactivateButton, &QPushButton::clicked, this, &AdminCatalogPage::onReactivate);
    connect(m_table, &QTableWidget::itemSelectionChanged, this, &AdminCatalogPage::onSelectionChanged);
    connect(m_table, &QTableWidget::cellDoubleClicked, this, &AdminCatalogPage::onRowActivated);

    updateButtonState();
    refresh();
}

void AdminCatalogPage::refresh()
{
    const BookListResult result = m_service->searchBooks(m_session,
                                                         m_keyword->text(),
                                                         m_showInactive->isChecked());
    if (!result.ok()) {
        m_books.clear();
        m_table->setRowCount(0);
        m_stats->setText(QStringLiteral("统计不可用：图书加载失败"));
        showFailure(QStringLiteral("加载图书失败"), result.message);
        return;
    }

    m_books = result.books;
    m_table->setRowCount(m_books.size());

    for (int row = 0; row < m_books.size(); ++row) {
        const BookRecord &book = m_books.at(row);

        auto *codeItem = readOnlyItem(book.code);
        codeItem->setData(Qt::UserRole, book.id);
        codeItem->setToolTip(book.code);
        m_table->setItem(row, 0, codeItem);
        auto *titleItem = readOnlyItem(book.title);
        titleItem->setToolTip(book.title);
        m_table->setItem(row, 1, titleItem);
        auto *authorItem = readOnlyItem(book.author);
        authorItem->setToolTip(book.author);
        m_table->setItem(row, 2, authorItem);
        m_table->setItem(row, 3, readOnlyItem(QString::number(book.totalCount),
                                              Qt::AlignCenter));
        auto *availableItem = readOnlyItem(QString::number(book.availableCount), Qt::AlignCenter);
        if (book.availableCount == 0)
            availableItem->setForeground(QColor(QStringLiteral("#c62828")));
        m_table->setItem(row, 4, availableItem);
        m_table->setItem(row, 5, readOnlyItem(QString::number(book.borrowedCount()),
                                              Qt::AlignCenter));

        auto *statusItem = readOnlyItem(book.isActive ? QStringLiteral("在架")
                                                      : QStringLiteral("已下架"),
                                        Qt::AlignCenter);
        statusItem->setForeground(book.isActive ? QColor(QStringLiteral("#2e7d32"))
                                                : QColor(QStringLiteral("#8a8a8a")));
        m_table->setItem(row, 6, statusItem);
    }

    int copyCount = 0;
    for (const BookRecord &book : m_books)
        copyCount += book.totalCount;

    const bool keywordFiltered = !m_keyword->text().trimmed().isEmpty();
    const bool includeInactive = m_showInactive->isChecked();
    const QString scope = keywordFiltered
        ? QStringLiteral("当前筛选结果（关键字）")
        : (includeInactive ? QStringLiteral("全馆（含已下架）")
                           : QStringLiteral("在架书目（不含已下架）"));
    const bool affected = keywordFiltered || !includeInactive;
    const QLocale locale(QLocale::Chinese, QLocale::China);
    m_stats->setText(QStringLiteral("%1：%2 种书目，%3 册馆藏 · %4")
                         .arg(scope)
                         .arg(locale.toString(m_books.size()))
                         .arg(locale.toString(copyCount))
                         .arg(affected ? QStringLiteral("统计受筛选影响")
                                       : QStringLiteral("统计未受筛选影响")));

    m_hint->setStyleSheet(QStringLiteral("color: #555;"));
    m_hint->setText(QStringLiteral("库存中的借出数量由借还业务写入，此处只读；"
                                   "鼠标悬停单元格可查看完整内容。"));

    updateButtonState();
}

int AdminCatalogPage::selectedBookId() const
{
    const QList<QTableWidgetItem *> selected = m_table->selectedItems();
    if (selected.isEmpty())
        return 0;
    const QTableWidgetItem *codeItem = m_table->item(selected.first()->row(), 0);
    return codeItem ? codeItem->data(Qt::UserRole).toInt() : 0;
}

const BookRecord *AdminCatalogPage::bookById(int id) const
{
    for (const BookRecord &book : m_books) {
        if (book.id == id)
            return &book;
    }
    return nullptr;
}

void AdminCatalogPage::updateButtonState()
{
    const int bookId = selectedBookId();
    const BookRecord *book = bookById(bookId);
    const bool hasSelection = book != nullptr;

    m_editButton->setEnabled(hasSelection);
    m_deactivateButton->setEnabled(hasSelection && book->isActive);
    m_reactivateButton->setEnabled(hasSelection && !book->isActive);
}

void AdminCatalogPage::onSelectionChanged()
{
    updateButtonState();
}

void AdminCatalogPage::onSearch()
{
    refresh();
}

void AdminCatalogPage::onAddBook()
{
    BookDialog dialog(BookDialog::Mode::Add, BookDraft{}, this);
    if (dialog.exec() != QDialog::Accepted)
        return;

    const BookResult result = m_service->addBook(m_session, dialog.draft());
    if (!result.ok()) {
        showFailure(QStringLiteral("新增图书失败"), result.message);
        return;
    }

    m_keyword->clear();
    m_showInactive->setChecked(false);
    refresh();
    m_hint->setStyleSheet(QStringLiteral("color: #2e7d32;"));
    m_hint->setText(QStringLiteral("已新增《%1》，入库 %2 册，可借 %2 册。")
                        .arg(result.book.title)
                        .arg(result.book.availableCount));
}

void AdminCatalogPage::onEditBook()
{
    const int bookId = selectedBookId();
    const BookRecord *book = bookById(bookId);
    if (!book)
        return;

    BookDraft initial;
    initial.code = book->code;
    initial.title = book->title;
    initial.author = book->author;
    initial.totalCount = book->totalCount;

    BookDialog dialog(BookDialog::Mode::Edit, initial, this);
    if (dialog.exec() != QDialog::Accepted)
        return;

    const BookDraft draft = dialog.draft();
    const BookResult updated = m_service->updateBook(m_session, bookId, draft);
    if (!updated.ok()) {
        showFailure(QStringLiteral("保存图书失败"), updated.message);
        return;
    }

    if (draft.totalCount != book->totalCount) {
        const BookResult adjusted = m_service->setTotalCount(m_session, bookId, draft.totalCount);
        if (!adjusted.ok()) {
            refresh();
            showFailure(QStringLiteral("调整馆藏失败"), adjusted.message);
            return;
        }
    }

    refresh();
    m_hint->setStyleSheet(QStringLiteral("color: #2e7d32;"));
    m_hint->setText(QStringLiteral("已保存《%1》。").arg(draft.title));
}

void AdminCatalogPage::onDeactivate()
{
    const int bookId = selectedBookId();
    const BookRecord *book = bookById(bookId);
    if (!book)
        return;

    const auto answer = QMessageBox::question(
        this,
        QStringLiteral("确认下架"),
        QStringLiteral("确定下架《%1》吗？下架后读者查不到该书，历史借阅记录仍保留。").arg(book->title),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);
    if (answer != QMessageBox::Yes)
        return;

    const OperationResult result = m_service->setBookActive(m_session, bookId, false);
    if (!result.ok()) {
        showFailure(QStringLiteral("下架失败"), result.message);
        return;
    }

    refresh();
    m_hint->setStyleSheet(QStringLiteral("color: #2e7d32;"));
    m_hint->setText(QStringLiteral("《%1》已下架，读者端不再展示。").arg(book->title));
}

void AdminCatalogPage::onReactivate()
{
    const int bookId = selectedBookId();
    const BookRecord *book = bookById(bookId);
    if (!book)
        return;

    const OperationResult result = m_service->setBookActive(m_session, bookId, true);
    if (!result.ok()) {
        showFailure(QStringLiteral("恢复上架失败"), result.message);
        return;
    }

    refresh();
    m_hint->setStyleSheet(QStringLiteral("color: #2e7d32;"));
    m_hint->setText(QStringLiteral("《%1》已恢复上架。").arg(book->title));
}

void AdminCatalogPage::onRowActivated(int row)
{
    if (row < 0)
        return;
    m_table->selectRow(row);
    onEditBook();
}

void AdminCatalogPage::showFailure(const QString &title, const QString &message)
{
    m_hint->setStyleSheet(QStringLiteral("color: #c62828;"));
    m_hint->setText(message);
    QMessageBox::warning(this, title, message);
}
