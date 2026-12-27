#ifndef ANALYZEIMAGE_H
#define ANALYZEIMAGE_H

#include <atomic>
#include <optional>
#include <string>
#include <vector>

#include <QMetaType>

#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>

#include "imageprocess.h"

struct TemplateSettings
{
    cv::Mat templateImage;   // образец для поиска
    double  threshold = 0.8; // порог уверенности совпадения (0..1)
};

struct ColorSettings
{
    int    B = 0;
    int    G = 0;
    int    R = 0;
    int    tolerance = 30;   // допуск по каждому каналу
    double minArea = 50.0;   // минимальная площадь объекта, px^2
};

// Результат анализа: что нашлось и что показать пользователю.
struct AnalysisResult
{
    bool     success = false;                 // выполнена ли операция
    cv::Mat  resultImage;                     // изображение для показа (пустое, если ничего нет)
    std::vector<DetectedObject> objects;      // заполняется в цветовом режиме
    std::optional<TemplateMatch> match;       // заполняется в режиме шаблона
    std::string message;                      // пояснение для статус-бара / сообщения
};

// Метаклассы: позволяют передавать настройки и результат между потоками.
Q_DECLARE_METATYPE(ColorSettings)
Q_DECLARE_METATYPE(TemplateSettings)
Q_DECLARE_METATYPE(AnalysisResult)

class AnalyzeImage
{
public:
    // Запуск по цветовой маске: маска -> контуры -> объекты -> отрисовка рамок.
    AnalysisResult start(const cv::Mat& image, const ColorSettings& settings);

    // Запуск по шаблону: поиск образца на всём изображении.
    AnalysisResult start(const cv::Mat& image, const TemplateSettings& settings);

    void stop();
    bool isRunning() const { return m_running; }
    bool isCanceled() const { return m_cancel.load(); }

private:
    bool m_running = false;
    // Флаг отмены: GUI-поток ставит его через stop(), аналитик проверяет
    // между этапами и корректно прерывается.
    std::atomic<bool> m_cancel{false};
    ImageProcess process_;
};

#endif // ANALYZEIMAGE_H