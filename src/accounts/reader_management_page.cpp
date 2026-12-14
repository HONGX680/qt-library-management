#include "reader_management_page.h"

#include "reader_account_service.h"
#include "reader_editor_dialog.h"

#include <QAbstractTableModel>
#include <QColor>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTableView>
#include <QVBoxLayout>

class ReaderTableModel : public QAbstractTableModel
{
public:
    explicit ReaderTableModel(QObject *parent = nullptr)
        : QAbstractTableModel(parent)
    {
    }

    int rowCount(const QModelIndex &parent = {}) const override
    {
        return parent.isValid() ? 0 : static_cast<int>(m_readers.size());
    }

    int columnCount(const QModelIndex &parent = {}) const override
    {
        return parent.isValid() ? 0 : 3;
    }

    QVariant data(const QModelIndex &index, int role) const override
    {
        if (!index.isValid() || index.row() < 0 || index.row() >= m_readers.size()) {
            return {};
        }

        const ReaderAccount &reader = m_readers.at(index.row());
        if (role == Qt::DisplayRole) {
            switch (index.column()) {
            case 0:
                return reader.username;
            case 1:
                return reader.displayName;
            case 2:
                return reader.isActive ? QStringLiteral("正常")
                                       : QStringLiteral("已停用");
            default:
                return {};
            }
        }
        if (role == Qt::TextAlignmentRole && index.column() == 2) {
            return Qt::AlignCenter;
        }
        if (role == Qt::ForegroundRole && !reader.isActive) {
            return QColor(QStringLiteral("#8a969c"));
        }
        if (role == Qt::UserRole) {
            return reader.id;
        }
        return {};
    }

    QVariant headerData(int section,
                        Qt::Orientation orientation,
                        int role) const override
    {
        if (role != Qt::DisplayRole || orientation != Qt::Horizontal) {
            return {};
        }
        switch (section) {
        case 0:
            return QStringLiteral("用户名");
        case 1:
            return QStringLiteral("姓名");
        case 2:
            return QStringLiteral("状态");
        default:
            return {};
        }
    }

    void setReaders(const QList<ReaderAccount> &readers)
    {
        beginResetModel();
        m_readers = readers;
        endResetModel();
    }

    ReaderAccount readerAt(int row) const
    {
        return m_readers.value(row);
    }

    int rowForId(int readerId) const
    {
        for (int row = 0; row < m_readers.size(); ++row) {
            if (m_readers.at(row).id == readerId) {
                return row;
            }
        }
        return -1;
    }

private:
    QList<ReaderAccount> m_readers;
};

ReaderManagementPage::ReaderManagementPage(ReaderAccountService &service,
                                           const UserSession &session,
                                           QWidget *parent)
    : QWidget(parent)
    , m_service(service)
    , m_session(session)
{
    setObjectName(QStringLiteral("ReaderManagementPage"));

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(32, 28, 32, 28);
    layout->setSpacing(18);

    auto *title = new QLabel(QStringLiteral("读者管理"), this);
    title->setObjectName(QStringLiteral("PageTitle"));

    auto *toolbar = new QHBoxLayout;
    toolbar->setSpacing(10);
    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setPlaceholderText(QStringLiteral("按用户名或姓名搜索"));
    m_searchEdit->setClearButtonEnabled(true);
    m_searchEdit->setMaximumWidth(360);

    auto *searchButton = new QPushButton(QStringLiteral("查询"), this);
    auto *refreshButton = new QPushButton(QStringLiteral("刷新"), this);
    auto *createButton = new QPushButton(QStringLiteral("新增读者"), this);
    createButton->setProperty("role", QStringLiteral("primary"));

    toolbar->addWidget(m_searchEdit, 1);
    toolbar->addWidget(searchButton);
    toolbar->addWidget(refreshButton);
    toolbar->addStretch();
    toolbar->addWidget(createButton);

    m_model = new ReaderTableModel(this);
    m_table = new QTableView(this);
    m_table->setModel(m_model);
    m_table->setAlternatingRowColors(true);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setShowGrid(false);
    m_table->verticalHeader()->hide();
    m_table->verticalHeader()->setDefaultSectionSize(42);
    m_table->horizontalHeader()->setHighlightSections(false);
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Fixed);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_table->setColumnWidth(0, 210);

    auto *footer = new QHBoxLayout;
    m_countLabel = new QLabel(this);
    m_editButton = new QPushButton(QStringLiteral("编辑"), this);
    m_toggleButton = new QPushButton(QStringLiteral("停用"), this);
    footer->addWidget(m_countLabel);
    footer->addStretch();
    footer->addWidget(m_editButton);
    footer->addWidget(m_toggleButton);

    layout->addWidget(title);
    layout->addLayout(toolbar);
    layout->addWidget(m_table, 1);
    layout->addLayout(footer);

    connect(searchButton, &QPushButton::clicked, this, [this] { refresh(); });
    connect(refreshButton, &QPushButton::clicked, this, [this] { refresh(); });
    connect(m_searchEdit, &QLineEdit::returnPressed, this, [this] { refresh(); });
    connect(createButton, &QPushButton::clicked, this, [this] { createReader(); });
    connect(m_editButton, &QPushButton::clicked, this, [this] { editSelectedReader(); });
    connect(m_toggleButton, &QPushButton::clicked, this,
            [this] { toggleSelectedReader(); });
    connect(m_table, &QTableView::doubleClicked, this,
            [this] { editSelectedReader(); });
    connect(m_table->selectionModel(), &QItemSelectionModel::selectionChanged, this,
            [this] { updateActionState(); });

    updateActionState();
    refresh();
}

void ReaderManagementPage::refresh()
{
    const auto selected = selectedReader();
    const int selectedId = selected ? selected->id : 0;
    const ReaderListResult result = m_service.listReaders(m_session, m_searchEdit->text());

    if (!result.ok) {
        m_model->setReaders({});
        m_countLabel->setText(result.message);
        updateActionState();
        return;
    }

    m_model->setReaders(result.readers);
    m_countLabel->setText(QStringLiteral("共 %1 位读者").arg(result.readers.size()));

    if (selectedId > 0) {
        const int row = m_model->rowForId(selectedId);
        if (row >= 0) {
            m_table->selectRow(row);
        }
    }
    updateActionState();
}

void ReaderManagementPage::openCreateReader()
{
    createReader();
}

std::optional<ReaderAccount> ReaderManagementPage::selectedReader() const
{
    const QModelIndexList rows = m_table->selectionModel()->selectedRows();
    if (rows.isEmpty()) {
        return std::nullopt;
    }
    const ReaderAccount reader = m_model->readerAt(rows.first().row());
    if (reader.id <= 0) {
        return std::nullopt;
    }
    return reader;
}

void ReaderManagementPage::createReader()
{
    ReaderEditorDialog dialog(ReaderEditorDialog::Mode::Create, {}, this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    const AccountOperationResult result =
        m_service.createReader(m_session, dialog.username(), dialog.displayName(),
                               dialog.password());
    if (!result.ok) {
        showOperationError(result);
        return;
    }
    refresh();
}

void ReaderManagementPage::editSelectedReader()
{
    const auto reader = selectedReader();
    if (!reader) {
        return;
    }

    ReaderEditorDialog dialog(ReaderEditorDialog::Mode::Edit, *reader, this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    ReaderUpdateInput input;
    input.id = reader->id;
    input.username = dialog.username();
    input.displayName = dialog.displayName();
    input.newPassword = dialog.password();

    const AccountOperationResult result = m_service.updateReader(m_session, input);
    if (!result.ok) {
        showOperationError(result);
        return;
    }
    refresh();
}

void ReaderManagementPage::toggleSelectedReader()
{
    const auto reader = selectedReader();
    if (!reader) {
        return;
    }

    const bool willDeactivate = reader->isActive;
    const QString action = willDeactivate ? QStringLiteral("停用")
                                         : QStringLiteral("启用");
    const QMessageBox::StandardButton answer = QMessageBox::question(
        this,
        QStringLiteral("%1读者").arg(action),
        QStringLiteral("确定要%1读者“%2”吗？").arg(action, reader->displayName),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);
    if (answer != QMessageBox::Yes) {
        return;
    }

    const AccountOperationResult result =
        m_service.setReaderActive(m_session, reader->id, !willDeactivate);
    if (!result.ok) {
        showOperationError(result);
        return;
    }
    refresh();
}

void ReaderManagementPage::updateActionState()
{
    const auto reader = selectedReader();
    const bool hasSelection = reader.has_value();
    m_editButton->setEnabled(hasSelection);
    m_toggleButton->setEnabled(hasSelection);
    if (reader) {
        m_toggleButton->setText(reader->isActive ? QStringLiteral("停用")
                                                 : QStringLiteral("启用"));
    } else {
        m_toggleButton->setText(QStringLiteral("停用"));
    }
}

void ReaderManagementPage::showOperationError(const AccountOperationResult &result)
{
    QMessageBox::warning(this, QStringLiteral("操作未完成"), result.message);
}
