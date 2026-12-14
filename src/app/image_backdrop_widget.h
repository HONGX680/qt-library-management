#pragma once

#include <QPixmap>
#include <QWidget>

class ImageBackdropWidget : public QWidget
{
public:
    explicit ImageBackdropWidget(const QString &imagePath,
                                 QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QPixmap m_background;
};
