#include "analysisworker.h"

AnalysisWorker::AnalysisWorker(QObject *parent)
    : QObject(parent)
{
}

void AnalysisWorker::runColor(cv::Mat image, ColorSettings settings)
{
    emit finished(analyzer_.start(image, settings));
}

void AnalysisWorker::runTemplate(cv::Mat image, TemplateSettings settings)
{
    emit finished(analyzer_.start(image, settings));
}

void AnalysisWorker::requestCancel()
{
    analyzer_.stop();
}