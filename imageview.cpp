#include "imageview.h"

#include <QPainter>
#include <QMouseEvent>

ImageView::ImageView(QWidget *parent)
    : QLabel(parent)
{
    setMinimumSize(320, 240);
    setMouseTracking(true);
}

QPixmap ImageView::matToPixmap(const cv::Mat &image)
{
    if (image.empty())
        return {};

    switch (image.type()) {
    case CV_8UC1: {
        // Маска (0/255) — как grayscale. copy() нужен, т.к. QImage::Format_Grayscale8
        // требует непрерывные данные, а у маски их может не быть.
        QImage img(image.data, image.cols, image.rows,
                   static_cast<int>(image.step), QImage::Format_Grayscale8);
        return QPixmap::fromImage(img.copy());
    }
    case CV_8UC3: {
        // В OpenCV каналы BGR, QImage ждёт RGB — rgbSwapped делает копию с обменом.
        QImage img(image.data, image.cols, image.rows,
                   static_cast<int>(image.step), QImage::Format_RGB888);
        return QPixmap::fromImage(img.rgbSwapped());
    }
    case CV_8UC4: {
        QImage img(image.data, image.cols, image.rows,
                   static_cast<int>(image.step), QImage::Format_RGBA8888);
        return QPixmap::fromImage(img.copy());
    }
    default:
        return {}; // неподдерживаемый тип канала
    }
}

void ImageView::setImage(const cv::Mat &image)
{
    m_pixmap = matToPixmap(image);
    m_overlayRect = QRect();
    update();
}

void ImageView::clearImage()
{
    m_pixmap = {};
    m_overlayRect = QRect();
    update();
}

bool ImageView::hasImage() const
{
    return !m_pixmap.isNull();
}

void ImageView::paintEvent(QPaintEvent * /*event*/)
{
    QPainter p(this);

    if (m_pixmap.isNull()) {
        // Пустое состояние: подсказка вместо картинки.
        p.drawText(rect(), Qt::AlignCenter | Qt::TextWordWrap, m_emptyText);
        return;
    }

    // Масштабируем с сохранением пропорций вписыванием в виджет.
    QSize scaled = m_pixmap.size().scaled(size(), Qt::KeepAspectRatio);
    m_offset = QPoint((width() - scaled.width()) / 2,
                      (height() - scaled.height()) / 2);
    m_scale = scaled.width() / double(m_pixmap.width());

    p.drawPixmap(m_offset, m_pixmap.scaled(scaled, Qt::KeepAspectRatio,
                                           Qt::SmoothTransformation));

    // Рамка текущего выделения — полупрозрачная красная.
    if (m_selecting || !m_overlayRect.isNull()) {
        QRect r = m_overlayRect;
        p.save();
        p.setOpacity(0.6);
        p.setPen(QPen(QColor(255, 60, 60), 2));
        p.setBrush(QColor(255, 60, 60, 60));
        p.drawRect(r);
        p.restore();
    }
}

void ImageView::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && !m_pixmap.isNull()) {
        m_selecting = true;
        m_selectStart = event->pos();
        m_overlayRect = QRect(m_selectStart, m_selectStart);
    }
    QLabel::mousePressEvent(event);
}

void ImageView::mouseMoveEvent(QMouseEvent *event)
{
    if (m_selecting) {
        m_overlayRect = QRect(m_selectStart, event->pos()).normalized();
        update();
    }
    QLabel::mouseMoveEvent(event);
}

void ImageView::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && m_selecting) {
        m_selecting = false;

        // Переводим координаты виджета в координаты изображения.
        QRect widgetRect = m_overlayRect.normalized();
        if (widgetRect.width() >= 3 && widgetRect.height() >= 3) {
            int x = int((widgetRect.left()   - m_offset.x()) / m_scale);
            int y = int((widgetRect.top()    - m_offset.y()) / m_scale);
            int w = int(widgetRect.width()   / m_scale);
            int h = int(widgetRect.height()  / m_scale);
            // Обрезаем по границам картинки.
            x = qMax(0, x);
            y = qMax(0, y);
            w = qMin(w, m_pixmap.width()  - x);
            h = qMin(h, m_pixmap.height() - y);
            emit roiSelected(QRect(x, y, w, h));
        } else {
            // Слишком мелкое выделение — сбрасываем рамку.
            m_overlayRect = QRect();
            update();
        }
    }
    QLabel::mouseReleaseEvent(event);
}