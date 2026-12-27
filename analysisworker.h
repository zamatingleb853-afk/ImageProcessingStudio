#ifndef ANALYSISWORKER_H
#define ANALYSISWORKER_H

#include <QObject>
#include <opencv2/core.hpp>

#include "analyzeimage.h"

// AnalysisWorker — запускает AnalyzeImage в фоновом потоке (его перемещают
// в QThread в MainWindow). GUI-поток не блокируется, даже если изображение
// большое. Результат возвращается сигналом finished() в поток GUI.
class AnalysisWorker : public QObject
{
    Q_OBJECT

public:
    explicit AnalysisWorker(QObject *parent = nullptr);

public slots:
    // Цветовой анализ (маска -> объекты -> рамки).
    void runColor(cv::Mat image, ColorSettings settings);
    // Поиск шаблона на изображении.
    void runTemplate(cv::Mat image, TemplateSettings settings);
    // Отмена текущего анализа (вызывается из GUI-потока, дёшево).
    void requestCancel();

signals:
    void finished(const AnalysisResult &result);

private:
    AnalyzeImage analyzer_;
};

#endif // ANALYSISWORKER_H