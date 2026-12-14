#include "image_backdrop_widget.h"

#include <QPainter>
#include <QPaintEvent>

ImageBackdropWidget::ImageBackdropWidget(const QString &imagePath, QWidget *parent)
    : QWidget(parent)
    , m_background(imagePath)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void ImageBackdropWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)

    QPainter painter(this);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.fillRect(rect(), QColor(QStringLiteral("#e8ece7")));

    if (m_background.isNull()) {
        return;
    }

    QSize targetSize = m_background.size();
    targetSize.scale(size(), Qt::KeepAspectRatioByExpanding);
    QRect targetRect(QPoint(0, 0), targetSize);
    targetRect.moveCenter(rect().center());
    painter.drawPixmap(targetRect, m_background);
}
