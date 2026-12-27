#include "imageprocess.h"
#include <algorithm>
#include <opencv2/geometry/2d.hpp>

namespace
{
// Подпись не должна уезжать за верхнюю кромку кадра:
// bounds.y - 10 при прижатой кверху рамке даёт отрицательную координату.
cv::Point labelPosition(const cv::Rect& bounds, int imageHeight)
{
    if (bounds.y < 25)
    {
        // рамка у верхней кромки — подпись ставим под ней
        return cv::Point(bounds.x, std::min(imageHeight - 1, bounds.y + bounds.height + 15));
    }
    return cv::Point(bounds.x, std::max(0, bounds.y - 10));
}
}

ImageProcess::ImageProcess() = default;

long long ImageProcess::getPixelCount(const cv::Mat& image)
{
    return static_cast<long long>(image.cols) * image.rows;
}

cv::Mat ImageProcess::croppedImage(const cv::Rect& roi, const cv::Mat& image)
{
    // correctRect раньше был объявлен, но не вызывался нигде — теперь roi проверяется здесь.
    if (!correctRect(roi, image))
    {
        return cv::Mat();
    }
    return image(roi).clone();
}

bool ImageProcess::correctRect(const cv::Rect& roi, const cv::Mat& image)
{
    // roi.x < image.cols и roi.y < image.rows следуют из проверки width/height,
    // поэтому их убрано как избыточные.
    return roi.x >= 0 && roi.y >= 0 &&
           roi.width  >  0 && roi.height >  0 &&
           roi.width  <= image.cols - roi.x &&
           roi.height <= image.rows - roi.y;
}

cv::Mat ImageProcess::resizeImage(const cv::Mat& original, int width, int height)
{
    if (original.empty() || width <= 0 || height <= 0)
    {
        return cv::Mat();
    }

    cv::Mat resized;
    cv::resize(original, resized, cv::Size(width, height));
    return resized;
}

cv::Mat ImageProcess::createColorMask(const cv::Mat& image, const cv::Scalar& lower, const cv::Scalar& upper)
{
    if (image.empty())
    {
        return cv::Mat();
    }

    // cv::inRange с 3-канальным Scalar требует 3-канальное (или 1-канальное) изображение,
    // иначе бросает cv::Exception.
    CV_Assert(image.depth() == CV_8U && (image.channels() == 1 || image.channels() == 3));

    cv::Mat mask;
    cv::inRange(image, lower, upper, mask);

    // Убираем одиночные шумовые пиксели: иначе findContours вернёт сотни
    // контуров по 1-4 пикселя от сжатия и антиалиасинга.
    const cv::Mat kernel = cv::getStructuringElement(cv::MORPH_RECT, cv::Size(3, 3));
    cv::morphologyEx(mask, mask, cv::MORPH_OPEN, kernel);

    return mask;
}

cv::Mat ImageProcess::createColorMask(const cv::Mat& image, int B, int G, int R, int tolerance)
{
    CV_Assert(image.channels() == 3);

    // clamp, чтобы не выйти за [0..255]
    const int loB = std::max(0, B - tolerance);
    const int hiB = std::min(255, B + tolerance);
    const int loG = std::max(0, G - tolerance);
    const int hiG = std::min(255, G + tolerance);
    const int loR = std::max(0, R - tolerance);
    const int hiR = std::min(255, R + tolerance);

    return createColorMask(image, cv::Scalar(loB, loG, loR), cv::Scalar(hiB, hiG, hiR));
}

std::vector<std::vector<cv::Point>> ImageProcess::findContours(const cv::Mat& mask)
{
    std::vector<std::vector<cv::Point>> contours;

    if (mask.empty())
    {
        return contours;
    }

    // В OpenCV 4.x перегруза cv::findContours без hierarchy больше нет —
    // вызов с 4 аргументами не компилировался (no matching function for call).
    cv::Mat hierarchy;
    cv::findContours(mask, contours, hierarchy, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);

    return contours;
}

std::vector<DetectedObject> ImageProcess::detectedObjects(const cv::Mat& mask, double minArea)
{
    std::vector<DetectedObject> objects;

    const auto contours = findContours(mask);
    objects.reserve(contours.size());

    for (const auto& contour : contours)
    {
        DetectedObject od;
        od.area = cv::contourArea(contour);

        if (od.area < minArea)
        {
            continue;
        }

        od.bounds = cv::boundingRect(contour);
        od.calculateCenter();
        objects.push_back(od);
    }

    return objects;
}

std::optional<cv::Rect> ImageProcess::maskBounds(const cv::Mat& mask)
{
    std::vector<cv::Point> points;
    cv::findNonZero(mask, points);

    if (points.empty())
    {
        return std::nullopt;
    }

    return cv::boundingRect(points);
}

std::optional<DetectedObject> ImageProcess::findLargestObject(const std::vector<DetectedObject>& objects)
{
    if (objects.empty())
    {
        return std::nullopt;
    }

    auto largest = std::max_element(objects.begin(), objects.end(),
                                    [](const DetectedObject& a, const DetectedObject& b) { return a.area < b.area; });

    return *largest;
}

cv::Mat ImageProcess::applyMorphology(const cv::Mat& image, MorphOp op,
                                      int kernelSize, int iterations)
{
    if (image.empty() || kernelSize < 1 || iterations < 1)
    {
        return cv::Mat();
    }

    // Ядро должно быть нечётным, иначе getStructuringElement не соберётся корректно.
    if (kernelSize % 2 == 0)
    {
        ++kernelSize;
    }

    cv::MorphTypes morphOp;
    switch (op) {
    case MorphOp::Erode:  morphOp = cv::MORPH_ERODE;  break;
    case MorphOp::Dilate: morphOp = cv::MORPH_DILATE; break;
    case MorphOp::Open:   morphOp = cv::MORPH_OPEN;   break;
    case MorphOp::Close:  morphOp = cv::MORPH_CLOSE;  break;
    }

    cv::Mat result;
    const cv::Mat kernel = cv::getStructuringElement(cv::MORPH_RECT,
                                                     cv::Size(kernelSize, kernelSize));
    cv::morphologyEx(image, result, morphOp, kernel, cv::Point(-1, -1), iterations);
    return result;
}

cv::Mat ImageProcess::drawBoundingBoxes(const cv::Mat& image, const std::vector<DetectedObject>& objects)
{
    // Было: cv::Mat changed(image.clone()) — конструктор из временного объекта, лишняя копия.
    cv::Mat canvas = image.clone();

    if (canvas.empty())
    {
        return canvas;
    }

    for (size_t i = 0; i < objects.size(); ++i)
    {
        const DetectedObject& od = objects[i];

        cv::rectangle(canvas, od.bounds, cv::Scalar(0, 255, 0), 3);
        cv::circle(canvas, od.center, 8, cv::Scalar(0, 255, 0), 1, cv::LINE_8);

        // Нумерация с 1 и без смещения (в main() было objectsOver100 + 1 -> первый объект "Object#2").
        cv::putText(canvas, "Object#" + std::to_string(i + 1), labelPosition(od.bounds, canvas.rows),cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(0, 255, 0), 2, cv::LINE_AA);
    }

    return canvas;
}

cv::Mat ImageProcess::drawBoundingBoxes(const cv::Mat& image, int B, int G, int R, int tolerance, double minArea)
{
    // Реализация общая для обоих прежних перегрузов — дублирования кода больше нет.
    const cv::Mat mask = createColorMask(image, B, G, R, tolerance);
    const auto objects = detectedObjects(mask,  minArea);

    return drawBoundingBoxes(image, objects);
}

std::optional<TemplateMatch> ImageProcess::matchTemplate(const cv::Mat& image,const cv::Mat& templateImage,double threshold)
{
    if (image.empty() || templateImage.empty())
    {
        return std::nullopt;
    }

    // Шаблон больше кадра — matchTemplate иначе бросит cv::Exception.
    if (templateImage.cols > image.cols || templateImage.rows > image.rows)
    {
        return std::nullopt;
    }

    // matchTemplate требует одинаковый тип у изображения и шаблона.
    cv::Mat tpl = templateImage;
    if (tpl.type() != image.type())
    {
        tpl.convertTo(tpl, image.type());
    }

    cv::Mat result;
    cv::matchTemplate(image, tpl, result, cv::TM_CCOEFF_NORMED);

    double maxScore = 0.0;
    cv::Point maxLoc;
    cv::minMaxLoc(result, nullptr, &maxScore, nullptr, &maxLoc);

    if (maxScore < threshold)
    {
        return std::nullopt;
    }

    TemplateMatch match;
    match.bounds = cv::Rect(maxLoc, tpl.size());
    match.center = cv::Point(maxLoc.x + tpl.cols / 2,
                             maxLoc.y + tpl.rows / 2);
    match.score  = maxScore;

    return match;
}
