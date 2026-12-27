#pragma once
#ifndef IMAGEPROCESS_H
#define IMAGEPROCESS_H
//#include <algorithm>
#include <iostream>
#include <optional>
//#include <string>
#include <vector>
#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
struct DetectedObject{
    cv::Rect bounds{};
    cv::Point center{};
    double area =0.0;
    void show()const{
        std::cout << "Ширина: "  << bounds.width  << "\n"
                  << "Высота: "  << bounds.height << "\n"
                  << "X: "       << bounds.x      << "\n"
                  << "Y: "       << bounds.y      << "\n"
                  << "Площадь: " << area          << "\n"
                  << "Центр: "   << center        << "\n";
    }
    void calculateCenter(){
        center.x = bounds.x + bounds.width  / 2;
        center.y = bounds.y + bounds.height / 2;
    }
};
// Операции морфологической обработки для GUI.
enum class MorphOp { Erode, Dilate, Open, Close };

struct TemplateMatch
{
    cv::Rect  bounds;   // где совпало
    cv::Point center;   // центр совпадения — по нему бот кликает
    double    score;    // уверенность 0..1 (TM_CCOEFF_NORMED)
};
class ImageProcess
{
public:
    ImageProcess();
    long long getPixelCount(const cv::Mat& image);

    // Возвращает пустую Mat, если roi не подходит (раньше cv::Exception прилетал из OpenCV).
    cv::Mat croppedImage(const cv::Rect& roi, const cv::Mat& image);

    bool correctRect(const cv::Rect& roi, const cv::Mat& image);

    // Пустая Mat, если image пуст или size не больше нуля (cv::resize иначе ассертует).
    cv::Mat resizeImage(const cv::Mat& original, int width, int height);

    // ---------- маски ----------
    // Точный диапазон по каналам BGR: lower <= пиксель <= upper.
    cv::Mat createColorMask(const cv::Mat& image, const cv::Scalar& lower, const cv::Scalar& upper);

    // "Центр +/- допуск". Именно это нужно для скриншотов: у реального экрана цвет
    // "плывёт" из-за сжатия, антиалиасинга и освещения, а точное совпадение
    // (lower == upper, как было раньше) даёт почти пустую маску и "Объект не найден" всегда.
    cv::Mat createColorMask(const cv::Mat& image, int B, int G, int R, int tolerance = 30);

    // ---------- контуры ----------
    // Аргумент — бинарная маска (1 канал, CV_8U), а не исходное изображение.
    // Имя параметра в .cpp теперь совпадает с заголовком.
    std::vector<std::vector<cv::Point>> findContours(const cv::Mat& mask);

    // ---------- объекты ----------
    // Тоже по бинарной маске. minArea по умолчанию 0, но для скриншотов почти
    // всегда нужен порог — иначе в список идут шумовые контуры в 1-4 пикселя.
    // (Два почти одинаковых перегруза объединены в один с параметром по умолчанию.)
    std::vector<DetectedObject> detectedObjects(const cv::Mat& mask, double minArea = 0.0);

    // Ограничивающий прямоугольник ВСЕХ непустых пикселей маски.
    // Нужен именно он, а не самый большой контур: буквы слова не соединены,
    // и findContours вернул бы отдельный контур на каждую букву.
    // Пустой optional, если в маске нет ни одного пикселя.
    std::optional<cv::Rect> maskBounds(const cv::Mat& mask);

    // ---------- отрисовка ----------
    // Рисуем в копию: исходное изображение не портим. Логирования здесь нет
    // (раньше drawBoundingBoxes печатал od.show() — побочный эффект в "рисующей" функции).
    cv::Mat drawBoundingBoxes(const cv::Mat& image, const std::vector<DetectedObject>& objects);

    // Удобная обёртка: цвет -> маска -> объекты -> отрисовка.
    cv::Mat drawBoundingBoxes(const cv::Mat& image, int B, int G, int R,
                              int tolerance = 30, double minArea = 0.0);

    // ---------- поиск UI-элемента ----------
    // Ищем вырезанный скриншот кнопки/надписи ("Рыбачить") на всём кадре.
    // std::nullopt, если совпадение слабее threshold — это и есть
    // "момент, когда надпись появилась".
    std::optional<TemplateMatch> matchTemplate(const cv::Mat& image,
                                               const cv::Mat& templateImage,
                                               double threshold = 0.8);

    // ---------- морфология ----------
    // Возвращает пустую Mat, если изображение пусто или параметры некорректны.
    cv::Mat applyMorphology(const cv::Mat& image, MorphOp op,
                            int kernelSize, int iterations);

    // ---------- выбор ----------
    std::optional<DetectedObject> findLargestObject(const std::vector<DetectedObject>& objects);

};

#endif // IMAGEPROCESS_H
