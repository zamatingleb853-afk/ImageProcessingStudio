// Тесты ядра обработки изображений (ImageProcess).
// Собираются как отдельный исполняемый файл и запускаются через CTest:
//   ctest --test-dir build
// Внешние зависимости не нужны: изображения создаются в памяти.
#include "imageprocess.h"

#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>

#include <cassert>
#include <cmath>
#include <iostream>

static int g_failures = 0;

// Счётчик белых пикселей маски (OpenCV 5 может вернуть многоканальную маску).
static int maskCount(const cv::Mat& m)
{
    if (m.empty())
        return 0;
    if (m.channels() == 3) {
        cv::Mat gray;
        cv::cvtColor(m, gray, cv::COLOR_BGR2GRAY);
        return cv::countNonZero(gray);
    }
    return cv::countNonZero(m);
}

#define CHECK(cond)                                                      \
    do {                                                                 \
        if (!(cond)) {                                                   \
            ++g_failures;                                                \
            std::cerr << "ОШИБКА: " << #cond << "  (" << __FILE__        \
                      << ":" << __LINE__ << ")\n";                       \
        }                                                                \
    } while (false)

// Тёмно-синий фон 200x200 с белым квадратом 50x50 в центре.
// Фон — детерминированный шум: у однотонного фона matchTemplate
// (TM_CCOEFF_NORMED) даёт ничьи, и тест был бы недостоверным.
static cv::Mat makeScene()
{
    cv::theRNG().state = 42;
    cv::Mat img(200, 200, CV_8UC3);
    cv::randu(img, cv::Scalar(10, 10, 20), cv::Scalar(50, 40, 70)); // тёмно-синий шум
    cv::Rect square(75, 75, 50, 50);
    cv::rectangle(img, square, cv::Scalar(250, 250, 250), cv::FILLED);
    return img;
}

static void testPixelCount()
{
    ImageProcess p;
    cv::Mat img = makeScene();
    CHECK(p.getPixelCount(img) == 200 * 200);
    CHECK(p.getPixelCount(cv::Mat()) == 0);
}

static void testCorrectRect()
{
    ImageProcess p;
    cv::Mat img = makeScene();
    CHECK(p.correctRect({10, 10, 50, 50}, img) == true);
    CHECK(p.correctRect({-5, -5, 50, 50}, img) == false);   // выходит за границы
    CHECK(p.correctRect({0, 0, 0, 10}, img) == false);      // нулевая сторона
    CHECK(p.correctRect({0, 0, 50, 50}, cv::Mat()) == false);
}

static void testCroppedImage()
{
    ImageProcess p;
    cv::Mat img = makeScene();
    cv::Mat crop = p.croppedImage({10, 10, 50, 50}, img);
    CHECK(!crop.empty());
    CHECK(crop.cols == 50 && crop.rows == 50);
    CHECK(p.croppedImage({-1, -1, 10, 10}, img).empty());   // некорректный roi
}

static void testResizeImage()
{
    ImageProcess p;
    cv::Mat img = makeScene();
    cv::Mat small = p.resizeImage(img, 100, 100);
    CHECK(!small.empty());
    CHECK(small.cols == 100 && small.rows == 100);
    CHECK(p.resizeImage(cv::Mat(), 10, 10).empty());        // пустое изображение
    CHECK(p.resizeImage(img, 0, 10).empty());               // некорректный размер
}

static void testCreateColorMask()
{
    ImageProcess p;
    cv::Mat img = makeScene();
    // Белый квадрат: B=G=R=250.
    cv::Mat mask = p.createColorMask(img, 240, 240, 240, 20);
    int whitePixels = maskCount(mask);
    CHECK(whitePixels == 50 * 50);                          // только квадрат
    CHECK(whitePixels < 200 * 200);                         // фон не попал в маску

    // Маска с заведомо невозможным диапазоном — пустая.
    cv::Mat none = p.createColorMask(img, 0, 0, 0, 0);
    // Фон (30,20,20) попадает только в узкий диапазон 0..0? Нет — не попадает.
    CHECK(maskCount(none) == 0);
}

static void testFindContours()
{
    ImageProcess p;
    cv::Mat img = makeScene();
    cv::Mat mask = p.createColorMask(img, 240, 240, 240, 20);
    auto contours = p.findContours(mask);
    CHECK(!contours.empty());
}

static void testDetectedObjects()
{
    ImageProcess p;
    cv::Mat img = makeScene();
    cv::Mat mask = p.createColorMask(img, 240, 240, 240, 20);
    auto objects = p.detectedObjects(mask, 100.0);
    CHECK(objects.size() == 1);
    if (!objects.empty()) {
        CHECK(objects[0].area > 100.0);
        CHECK(objects[0].bounds.width > 0 && objects[0].bounds.height > 0);
        // Центр квадрата (75..125, 75..125) — примерно (100, 100).
        objects[0].calculateCenter();
        CHECK(std::abs(objects[0].center.x - 100) <= 2);
        CHECK(std::abs(objects[0].center.y - 100) <= 2);
    }
    // Пустая маска — объекты не найдены.
    CHECK(p.detectedObjects(cv::Mat(), 0.0).empty());
}

static void testMaskBounds()
{
    ImageProcess p;
    cv::Mat img = makeScene();
    cv::Mat mask = p.createColorMask(img, 240, 240, 240, 20);
    auto bounds = p.maskBounds(mask);
    CHECK(bounds.has_value());
    if (bounds.has_value()) {
        CHECK(bounds->x == 75 && bounds->y == 75);
        CHECK(bounds->width == 50 && bounds->height == 50);
    }
    CHECK(!p.maskBounds(cv::Mat()).has_value());
}

static void testDrawBoundingBoxes()
{
    ImageProcess p;
    cv::Mat img = makeScene();
    cv::Mat srcCopy = img.clone();
    cv::Mat out = p.drawBoundingBoxes(img, 240, 240, 240, 20, 100.0);
    CHECK(!out.empty());
    CHECK(out.size == srcCopy.size);
    // Исходное изображение не изменено (рисуем в копию).
    CHECK(cv::norm(srcCopy, img) == 0);
}

static void testMorphology()
{
    ImageProcess p;
    // Белый квадрат на чёрном фоне: у полностью белого кадра эрозия
    // ничего не меняет, тест был бы бессмысленным.
    cv::Mat img(50, 50, CV_8UC1, cv::Scalar(0));
    cv::rectangle(img, cv::Rect(10, 10, 20, 20), cv::Scalar(255), cv::FILLED);
    // Эрозия уменьшает белый объект.
    cv::Mat eroded = p.applyMorphology(img, MorphOp::Erode, 3, 1);
    CHECK(!eroded.empty());
    CHECK(maskCount(eroded) < maskCount(img));
    // Дилатация увеличивает.
    cv::Mat dilated = p.applyMorphology(img, MorphOp::Dilate, 3, 1);
    CHECK(maskCount(dilated) >= maskCount(img));
    // Некорректные параметры — пустая Mat, без исключения.
    CHECK(p.applyMorphology(img, MorphOp::Open, 0, 1).empty());
    CHECK(p.applyMorphology(cv::Mat(), MorphOp::Close, 3, 1).empty());
}

static void testFindLargestObject()
{
    ImageProcess p;
    std::vector<DetectedObject> objects(2);
    objects[0].bounds = {0, 0, 10, 10};
    objects[0].area = 100;
    objects[1].bounds = {5, 5, 40, 40};
    objects[1].area = 1600;
    auto largest = p.findLargestObject(objects);
    CHECK(largest.has_value());
    if (largest.has_value()) {
        CHECK(largest->area == 1600);
    }
    CHECK(!p.findLargestObject({}).has_value());
}

static void testMatchTemplate()
{
    ImageProcess p;
    cv::Mat img = makeScene();
    // Шаблон — вырезка куста: клонируем, иначе временная Mat умрёт.
    cv::Mat tmpl = img.clone()(cv::Range(75, 125), cv::Range(75, 125)).clone();
    auto found = p.matchTemplate(img, tmpl, 0.9);
    CHECK(found.has_value());
    if (found.has_value()) {
        CHECK(found->score > 0.9);
        // совпадение должно быть рядом с исходным квадратом (допускаем погрешность)
        CHECK(std::abs(found->bounds.x - 75) <= 1 && std::abs(found->bounds.y - 75) <= 1);
    }
    // Шаблон, которого нет на изображении, не находится.
    cv::Mat missing(30, 30, CV_8UC3, cv::Scalar(255, 0, 0));
    CHECK(!p.matchTemplate(img, missing, 0.99).has_value());
}

int main()
{
    std::cout << "testPixelCount..." << std::endl;    testPixelCount();
    std::cout << "testCorrectRect..." << std::endl;   testCorrectRect();
    std::cout << "testCroppedImage..." << std::endl;  testCroppedImage();
    std::cout << "testResizeImage..." << std::endl;   testResizeImage();
    std::cout << "testCreateColorMask..." << std::endl; testCreateColorMask();
    std::cout << "testFindContours..." << std::endl;  testFindContours();
    std::cout << "testDetectedObjects..." << std::endl; testDetectedObjects();
    std::cout << "testMaskBounds..." << std::endl;    testMaskBounds();
    std::cout << "testDrawBoundingBoxes..." << std::endl; testDrawBoundingBoxes();
    std::cout << "testMorphology..." << std::endl;    testMorphology();
    std::cout << "testFindLargestObject..." << std::endl; testFindLargestObject();
    std::cout << "testMatchTemplate..." << std::endl; testMatchTemplate();

    if (g_failures == 0) {
        std::cout << "Все тесты ядра пройдены.\n";
        return 0;
    }
    std::cout << "Провалено проверок: " << g_failures << "\n";
    return 1;
}
