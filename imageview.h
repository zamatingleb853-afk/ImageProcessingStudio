#ifndef IMAGEVIEW_H
#define IMAGEVIEW_H

#include <QLabel>
#include <QPixmap>
#include <QRect>
#include <opencv2/core.hpp>

// ImageView — отображает cv::Mat и позволяет выделять ROI мышью.
// При отпускании кнопки мыши излучает roiSelected(QRect) в координатах
// исходного изображения (не виджета), чтобы MainWindow мог сразу передать
// его в ImageProcess::croppedImage().
class ImageView : public QLabel
{
    Q_OBJECT

public:
    explicit ImageView(QWidget *parent = nullptr);

    void setImage(const cv::Mat &image);
    void clearImage();
    bool hasImage() const;

signals:
    void roiSelected(const QRect &rect);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    // BGR/GRAY/RGBA -> QPixmap. Пустая Mat даёт пустой pixmap.
    static QPixmap matToPixmap(const cv::Mat &image);

    // Масштаб и смещение, с которыми картинка рисуется сейчас,
    // нужны для перевода координат виджета в координаты изображения.
    double m_scale = 1.0;
    QPoint m_offset;

    QPixmap m_pixmap;      // показываемая картинка
    bool m_selecting = false;
    QPoint m_selectStart;  // точка начала выделения в координатах виджета
    QRect m_overlayRect;   // рамка выделения поверх картинки
    QString m_emptyText = QStringLiteral("Изображение не загружено");
};

#endif // IMAGEVIEW_H