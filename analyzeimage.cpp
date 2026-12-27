#include "analyzeimage.h"

AnalysisResult AnalyzeImage::start(const cv::Mat& image, const ColorSettings& settings)
{
    AnalysisResult result;

    // Новый запуск сбрасывает флаг отмены предыдущего.
    m_cancel = false;

    if (image.empty()) {
        result.message = "Изображение пустое";
        return result;
    }
    if (image.channels() != 3) {
        result.message = "Цветовой анализ требует цветное (BGR) изображение";
        return result;
    }

    if (m_running) {
        result.message = "Анализ уже выполняется";
        return result;
    }
    m_running = true;

    // "Центр +/- допуск": у реального изображения цвет плавает из-за сжатия
    // и антиалиасинга, точное совпадение даёт почти пустую маску.
    const cv::Mat mask = process_.createColorMask(image,settings.B, settings.G, settings.R,settings.tolerance);

    // Точка отмены: пользователь мог нажать «Стоп» во время построения маски.
    if (m_cancel) {
        m_running = false;
        result.message = "Анализ остановлен пользователем";
        return result;
    }

    const auto objects = process_.detectedObjects(mask, settings.minArea);

    m_running = false;

    if (objects.empty()) {
        // Показываем маску: по ней видно, что цвет задан слишком строго.
        result.success   = true;
        result.resultImage = mask;
        result.message   = "Объекты не найдены";
        return result;
    }

    result.success     = true;
    result.objects     = objects;
    result.resultImage = process_.drawBoundingBoxes(image, objects);
    result.message     = "Найдено объектов: " + std::to_string(objects.size());
    return result;
}

AnalysisResult AnalyzeImage::start(const cv::Mat& image, const TemplateSettings& settings)
{
    AnalysisResult result;

    m_cancel = false;

    if (image.empty() || settings.templateImage.empty()) {
        result.message = "Изображение или шаблон пусты";
        return result;
    }

    if (m_running) {
        result.message = "Анализ уже выполняется";
        return result;
    }
    m_running = true;

    const auto match = process_.matchTemplate(image, settings.templateImage,
                                              settings.threshold);

    if (m_cancel) {
        m_running = false;
        result.message = "Анализ остановлен пользователем";
        return result;
    }

    m_running = false;

    if (!match) {
        // Совпадение слабее порога — это штатная ситуация, не ошибка.
        result.message = "Совпадение не найдено (порог " +std::to_string(settings.threshold) + ")";
        return result;
    }

    cv::Mat canvas = image.clone();
    cv::rectangle(canvas, match->bounds, cv::Scalar(0, 255, 0), 3);
    cv::putText(canvas, "score=" + std::to_string(match->score),cv::Point(match->bounds.x, std::max(0, match->bounds.y - 10)),cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(0, 255, 0), 2, cv::LINE_AA);

    result.success     = true;
    result.match       = match;
    result.resultImage = canvas;
    result.message     = "Совпадение найдено (score=" + std::to_string(match->score) + ")";
    return result;
}

void AnalyzeImage::stop()
{
    // Просим фоновый анализ прерваться на ближайшей проверке.
    m_cancel = true;
}