#include "library_brand_widget.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QVBoxLayout>

LibraryBrandWidget::LibraryBrandWidget(QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    auto *textLayout = new QVBoxLayout;
    textLayout->setContentsMargins(0, 0, 0, 0);
    textLayout->setSpacing(1);

    auto *title = new QLabel(QStringLiteral("图书管理系统"), this);
    title->setObjectName(QStringLiteral("LibraryTitle"));
    auto *subtitle =
        new QLabel(QStringLiteral("LIBRARY MANAGEMENT SYSTEM"), this);
    subtitle->setObjectName(QStringLiteral("LibrarySubtitle"));

    textLayout->addWidget(title);
    textLayout->addWidget(subtitle);

    layout->addLayout(textLayout);
}
