#pragma once

#include "catalog/catalog_types.h"
#include "common/session.h"

#include <QVector>
#include <QWidget>

class CatalogService;
class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;

// 管理员图书管理页：列表、搜索、新增、编辑、下架 / 恢复上架。
class AdminCatalogPage : public QWidget {
    Q_OBJECT

public:
    AdminCatalogPage(CatalogService *service, const UserSession &session, QWidget *parent = nullptr);

    void refresh();

private slots:
    void onSearch();
    void onAddBook();
    void onEditBook();
    void onDeactivate();
    void onReactivate();
    void onSelectionChanged();
    void onRowActivated(int row);

private:
    int selectedBookId() const;
    const BookRecord *bookById(int id) const;
    void updateButtonState();
    void showFailure(const QString &title, const QString &message);

    CatalogService *m_service = nullptr;
    UserSession m_session;

    QLineEdit *m_keyword = nullptr;
    QCheckBox *m_showInactive = nullptr;
    QTableWidget *m_table = nullptr;
    QPushButton *m_editButton = nullptr;
    QPushButton *m_deactivateButton = nullptr;
    QPushButton *m_reactivateButton = nullptr;
    QLabel *m_stats = nullptr;
    QLabel *m_hint = nullptr;

    QVector<BookRecord> m_books;
};
