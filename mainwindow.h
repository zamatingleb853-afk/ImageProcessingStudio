#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <opencv2/core.hpp>

#include "imageprocess.h"
#include "analyzeimage.h"
#include "analysisworker.h"
#include "imageview.h"
#include "videoprocessor.h"

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
class QThread;
class QTimer;
QT_END_NAMESPACE

// Метаклассы для ColorSettings/TemplateSettings/AnalysisResult объявлены
// в analyzeimage.h; cv::Mat регистрируется в конструкторе qRegisterMetaType.

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private slots:
    void openImage();
    void saveImage();
    void applyResize();
    void applyCrop();
    void applyColorMask();
    void detectObjects();
    void applyMorphology();
    void findTemplate();
    void stopAnalysis();
    void resetToSource();
    void handleRoiSelected(const QRect &rect);
    void clearAll();
    void openVideo();
    void toggleVideoPlayback();
    void onVideoTimer();
    void saveProcessedVideo();

private slots:
    // Приходит из фонового потока, когда анализ завершён (или отменён).
    void onAnalysisFinished(const AnalysisResult &result);

private:
    void setupActions();
    void showResult(const cv::Mat &image);
    void setStatusMessage(const QString &text);
    void setAnalysisBusy(bool busy);
    void stopVideoPlayback();
    cv::Mat processVideoFrame(const cv::Mat &frame); // та же обработка, что при воспроизведении
    QString videoPath_;   // путь к открытому видео (нужен для сохранения)

    Ui::MainWindow *ui;
    ImageProcess processor_;
    QThread *analysisThread_ = nullptr;   // фон для тяжёлых операций
    AnalysisWorker *analysisWorker_ = nullptr;
    bool analysisBusy_ = false;
    cv::Mat sourceImage_;   // исходное изображение (не портим)
    cv::Mat workingImage_;  // текущий результат операций
    cv::Mat analysisBase_;  // чистая база для анализа (без нарисованных рамок)
    cv::Rect  lastRoi_;     // последний выделенный ROI
    bool hasRoi_ = false;
    VideoProcessor video_;      // текущее видео (если открыто)
    QTimer *videoTimer_ = nullptr; // таймер воспроизведения
    bool videoPlaying_ = false;
};

#endif // MAINWINDOW_H