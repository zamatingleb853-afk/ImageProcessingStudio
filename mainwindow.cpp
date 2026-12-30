#include "mainwindow.h"
#include "./ui_mainwindow.h"

#include <QFileDialog>
#include <QMessageBox>
#include <QMenuBar>
#include <QCoreApplication>
#include <QThread>
#include <QTimer>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/videoio.hpp>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    setupActions();

    // Типы для передачи между потоками (queued-вызовы и сигналы).
    qRegisterMetaType<cv::Mat>("cv::Mat");
    qRegisterMetaType<AnalysisResult>("AnalysisResult");
    qRegisterMetaType<ColorSettings>("ColorSettings");
    qRegisterMetaType<TemplateSettings>("TemplateSettings");

    // Фоновый поток для анализа: GUI не блокируется на больших изображениях.
    analysisThread_ = new QThread(this);
    analysisWorker_ = new AnalysisWorker;
    analysisWorker_->moveToThread(analysisThread_);
    connect(analysisThread_, &QThread::finished,
            analysisWorker_, &QObject::deleteLater);
    connect(analysisWorker_, &AnalysisWorker::finished,
            this, &MainWindow::onAnalysisFinished, Qt::QueuedConnection);
    analysisThread_->start();

    // ImageView из .ui отдаёт выделение — сохраняем ROI и обновляем подпись кнопки.
    connect(ui->imageView, &ImageView::roiSelected,
            this, &MainWindow::handleRoiSelected);
    ui->btnCrop->setEnabled(false);
    ui->btnSave->setEnabled(false);
    ui->btnResize->setEnabled(false);
    ui->btnMask->setEnabled(false);
    ui->btnDetect->setEnabled(false);
    ui->btnMorph->setEnabled(false);
    ui->btnResetSource->setEnabled(false);
    ui->btnStop->setEnabled(false);
    ui->btnVideoPlay->setEnabled(false);
    ui->btnVideoSave->setEnabled(false);

    // Таймер воспроизведения видео.
    videoTimer_ = new QTimer(this);
    connect(videoTimer_, &QTimer::timeout, this, &MainWindow::onVideoTimer);
}

MainWindow::~MainWindow()
{
    analysisWorker_->deleteLater();
    analysisThread_->quit();
    analysisThread_->wait();
    delete ui;
}

void MainWindow::setupActions()
{
    connect(ui->actionOpen,  &QAction::triggered, this, &MainWindow::openImage);
    connect(ui->actionSave,  &QAction::triggered, this, &MainWindow::saveImage);
    connect(ui->btnOpen,     &QPushButton::clicked, this, &MainWindow::openImage);
    connect(ui->btnSave,     &QPushButton::clicked, this, &MainWindow::saveImage);
    connect(ui->btnClear,    &QPushButton::clicked, this, &MainWindow::clearAll);
    connect(ui->btnResize,   &QPushButton::clicked, this, &MainWindow::applyResize);
    connect(ui->btnCrop,     &QPushButton::clicked, this, &MainWindow::applyCrop);
    connect(ui->btnMask,     &QPushButton::clicked, this, &MainWindow::applyColorMask);
    connect(ui->btnDetect,   &QPushButton::clicked, this, &MainWindow::detectObjects);
    connect(ui->btnMorph,    &QPushButton::clicked, this, &MainWindow::applyMorphology);
    connect(ui->btnTemplate, &QPushButton::clicked, this, &MainWindow::findTemplate);
    connect(ui->btnStop,     &QPushButton::clicked, this, &MainWindow::stopAnalysis);
    connect(ui->btnResetSource, &QPushButton::clicked, this, &MainWindow::resetToSource);
    connect(ui->btnOpenVideo,  &QPushButton::clicked, this, &MainWindow::openVideo);
    connect(ui->btnVideoPlay,  &QPushButton::clicked, this, &MainWindow::toggleVideoPlayback);
    connect(ui->btnVideoSave,  &QPushButton::clicked, this, &MainWindow::saveProcessedVideo);
    connect(ui->actionAbout, &QAction::triggered, this, [this] {
        QMessageBox::about(this, tr("О программе"),
            tr("<h3>Image Processing Studio</h3>"
               "<p>Обработка изображений и компьютерное зрение "
               "на Qt и OpenCV.</p>"));
    });
}

void MainWindow::setStatusMessage(const QString &text)
{
    statusBar()->showMessage(text, 5000);
}

void MainWindow::showResult(const cv::Mat &image)
{
    if (image.empty()) {
        QMessageBox::warning(this, tr("Ошибка"),
            tr("Операция вернула пустое изображение."));
        return;
    }
    workingImage_ = image;
    ui->imageView->setImage(workingImage_);
    ui->btnSave->setEnabled(true);
    setStatusMessage(tr("Размер: %1 x %2, каналов: %3")
        .arg(image.cols).arg(image.rows).arg(image.channels()));
}

void MainWindow::openImage()
{
    const QString path = QFileDialog::getOpenFileName(
        this, tr("Открыть изображение"), QString(),
        tr("Изображения (*.png *.jpg *.jpeg *.bmp *.tif *.tiff);;Все файлы (*)"));

    if (path.isEmpty())
        return;

    cv::Mat image = cv::imread(path.toStdString());
    if (image.empty()) {
        QMessageBox::warning(this, tr("Ошибка"),
            tr("Не удалось загрузить изображение:\n%1").arg(path));
        setStatusMessage(tr("Ошибка загрузки файла"));
        return;
    }

    sourceImage_  = image;
    workingImage_ = image;
    analysisBase_ = image;   // база анализа = чистое изображение
    hasRoi_ = false;
    // Разрешаем операции над загруженным изображением;
    // обрезать и искать шаблон можно сразу — если ROI не выделен,
    // покажем подсказку.
    ui->btnSave->setEnabled(true);
    ui->btnResize->setEnabled(true);
    ui->btnMask->setEnabled(true);
    ui->btnDetect->setEnabled(true);
    ui->btnMorph->setEnabled(true);
    ui->btnCrop->setEnabled(true);
    ui->btnTemplate->setEnabled(true);
    ui->btnResetSource->setEnabled(true);
    ui->imageView->setImage(sourceImage_);
    setStatusMessage(tr("Загружено: %1 (%2 x %3)")
        .arg(path).arg(image.cols).arg(image.rows));
}

void MainWindow::saveImage()
{
    if (workingImage_.empty()) {
        QMessageBox::warning(this, tr("Ошибка"), tr("Нет изображения для сохранения."));
        return;
    }

    const QString path = QFileDialog::getSaveFileName(
        this, tr("Сохранить результат"), QString(),
        tr("Изображения (*.png *.jpg *.bmp);;Все файлы (*)"));

    if (path.isEmpty())
        return;

    if (!cv::imwrite(path.toStdString(), workingImage_)) {
        QMessageBox::warning(this, tr("Ошибка"),
            tr("Не удалось сохранить изображение:\n%1").arg(path));
        setStatusMessage(tr("Ошибка сохранения файла"));
        return;
    }
    setStatusMessage(tr("Сохранено: %1").arg(path));
}

void MainWindow::clearAll()
{
    stopVideoPlayback();
    video_.release();
    ui->btnVideoPlay->setEnabled(false);
    sourceImage_  = cv::Mat();
    workingImage_ = cv::Mat();
    analysisBase_ = cv::Mat();
    hasRoi_ = false;
    lastRoi_ = cv::Rect();
    ui->btnCrop->setEnabled(false);
    ui->btnSave->setEnabled(false);
    ui->btnResize->setEnabled(false);
    ui->btnMask->setEnabled(false);
    ui->btnDetect->setEnabled(false);
    ui->btnMorph->setEnabled(false);
    ui->btnTemplate->setEnabled(false);
    ui->btnResetSource->setEnabled(false);
    ui->imageView->clearImage();
    setStatusMessage(tr("Сброшено"));
}

void MainWindow::resetToSource()
{
    if (sourceImage_.empty()) {
        QMessageBox::warning(this, tr("Ошибка"),
            tr("Сначала загрузите изображение."));
        return;
    }

    // Возвращаем рабочую картинку и базу анализа к исходному состоянию:
    // все нарисованные рамки и маски убираются.
    workingImage_ = sourceImage_;
    analysisBase_ = sourceImage_;
    hasRoi_ = false;
    lastRoi_ = cv::Rect();
    ui->imageView->setImage(sourceImage_);
    ui->btnSave->setEnabled(true);
    setStatusMessage(tr("Возврат к исходному изображению (%1 x %2)")
        .arg(sourceImage_.cols).arg(sourceImage_.rows));
}

void MainWindow::handleRoiSelected(const QRect &rect)
{
    lastRoi_ = cv::Rect(rect.x(), rect.y(), rect.width(), rect.height());
    hasRoi_ = true;
    ui->btnCrop->setEnabled(!sourceImage_.empty());
    ui->btnTemplate->setEnabled(!sourceImage_.empty());
    setStatusMessage(tr("Выделена область: %1 x %2 в (%3, %4)")
        .arg(rect.width()).arg(rect.height()).arg(rect.x()).arg(rect.y()));
}

void MainWindow::applyResize()
{
    if (workingImage_.empty()) {
        QMessageBox::warning(this, tr("Ошибка"), tr("Сначала загрузите изображение."));
        return;
    }

    const int w = ui->spinResizeW->value();
    const int h = ui->spinResizeH->value();

    cv::Mat resized = processor_.resizeImage(workingImage_, w, h);
    if (resized.empty()) {
        QMessageBox::warning(this, tr("Ошибка"),
            tr("Недопустимый размер: %1 x %2").arg(w).arg(h));
        return;
    }

    analysisBase_ = resized;   // новая база анализа — чистый результат
    showResult(resized);
    setStatusMessage(tr("Изменено до %1 x %2").arg(w).arg(h));
}

void MainWindow::applyCrop()
{
    if (!hasRoi_ || sourceImage_.empty()) {
        QMessageBox::warning(this, tr("Ошибка"),
            tr("Сначала загрузите изображение и выделите область мышью."));
        return;
    }

    // CroppedImage сам проверяет ROI через correctRect и возвращает пустую Mat,
    // если она не подходит.
    cv::Mat cropped = processor_.croppedImage(lastRoi_, workingImage_);
    if (cropped.empty()) {
        QMessageBox::warning(this, tr("Ошибка"),
            tr("Выделенная область не подходит для обрезки."));
        return;
    }

    analysisBase_ = cropped;
    showResult(cropped);
    setStatusMessage(tr("Обрезано до %1 x %2")
        .arg(cropped.cols).arg(cropped.rows));
}

void MainWindow::applyColorMask()
{
    if (workingImage_.empty() || workingImage_.channels() != 3) {
        QMessageBox::warning(this, tr("Ошибка"),
            tr("Маска доступна только для цветных (BGR) изображений."));
        return;
    }

    const int b = ui->spinB->value();
    const int g = ui->spinG->value();
    const int r = ui->spinR->value();
    const int tol = ui->spinTol->value();

    // "Центр ± допуск": у реального изображения цвет плавает из-за сжатия,
    // точное совпадение даёт почти пустую маску.
    cv::Mat mask = processor_.createColorMask(workingImage_, b, g, r, tol);
    if (mask.empty()) {
        QMessageBox::warning(this, tr("Ошибка"), tr("Не удалось построить маску."));
        return;
    }

    analysisBase_ = mask;
    showResult(mask);
    setStatusMessage(tr("Маска: B=%1 G=%2 R=%3 ±%4").arg(b).arg(g).arg(r).arg(tol));
}

void MainWindow::detectObjects()
{
    if (analysisBase_.empty() || analysisBase_.channels() != 3) {
        QMessageBox::warning(this, tr("Ошибка"),
            tr("Поиск объектов доступен для цветных (BGR) изображений."));
        return;
    }
    if (analysisBusy_) {
        setStatusMessage(tr("Анализ уже выполняется — дождитесь окончания"));
        return;
    }

    // Параметры для запуска анализа — из полей панели управления.
    ColorSettings settings;
    settings.B         = ui->spinB->value();
    settings.G         = ui->spinG->value();
    settings.R         = ui->spinR->value();
    settings.tolerance = ui->spinTol->value();
    settings.minArea   = ui->spinMinArea->value();

    // Копия уходит в фоновый поток — GUI не блокируется.
    // Важно: анализируем analysisBase_ (чистое изображение без старых рамок),
    // иначе повторные запуски рисовали бы новые объекты поверх старых.
    setAnalysisBusy(true);
    QMetaObject::invokeMethod(analysisWorker_, [this, img = analysisBase_, settings] {
        analysisWorker_->runColor(img, settings);
    }, Qt::QueuedConnection);
    setStatusMessage(tr("Анализ запущен..."));
}

void MainWindow::findTemplate()
{
    if (analysisBase_.empty()) {
        QMessageBox::warning(this, tr("Ошибка"),
            tr("Сначала загрузите изображение."));
        return;
    }
    if (!hasRoi_) {
        QMessageBox::warning(this, tr("Ошибка"),
            tr("Сначала выделите образец мышью: зажмите левую кнопку на "
               "изображении и потяните — появится красная рамка.\n"
               "После этого кнопка найдёт такой образец на всём изображении."));
        return;
    }
    if (analysisBusy_) {
        setStatusMessage(tr("Анализ уже выполняется — дождитесь окончания"));
        return;
    }

    // Образец — выделенный ROI; ищем его на чистом изображении (analysisBase_),
    // чтобы старые нарисованные рамки не искажали результат.
    cv::Mat templateImage = analysisBase_(lastRoi_);
    if (templateImage.empty()) {
        QMessageBox::warning(this, tr("Ошибка"),
            tr("Выделенная область недоступна."));
        return;
    }

    TemplateSettings settings;
    settings.templateImage = templateImage.clone();
    settings.threshold     = 0.8;

    setAnalysisBusy(true);
    QMetaObject::invokeMethod(analysisWorker_, [this, img = analysisBase_, settings] {
        analysisWorker_->runTemplate(img, settings);
    }, Qt::QueuedConnection);
    setStatusMessage(tr("Поиск шаблона запущен..."));
}

void MainWindow::stopAnalysis()
{
    if (!analysisBusy_)
        return;

    // Отметка отмены уходит в фоновый поток; результат всё равно придёт
    // сигналом finished() с сообщением "Анализ остановлен".
    QMetaObject::invokeMethod(analysisWorker_, "requestCancel", Qt::QueuedConnection);
    setStatusMessage(tr("Остановка анализа..."));
}

void MainWindow::setAnalysisBusy(bool busy)
{
    analysisBusy_ = busy;
    ui->btnStop->setEnabled(busy);
    ui->btnDetect->setEnabled(!busy && !analysisBase_.empty());
    ui->btnTemplate->setEnabled(!busy && !analysisBase_.empty());
}

void MainWindow::onAnalysisFinished(const AnalysisResult &result)
{
    setAnalysisBusy(false);

    if (!result.success) {
        // Отмена пользователем — не ошибка, остальные случаи показываем.
        if (QString::fromStdString(result.message).contains(u8"остановлен")) {
            setStatusMessage(tr("Анализ остановлен"));
        } else {
            QMessageBox::warning(this, tr("Анализ"),
                tr("Анализ не выполнен: %1").arg(
                    QString::fromStdString(result.message)));
            setStatusMessage(tr("Ошибка анализа"));
        }
        return;
    }

    if (result.resultImage.empty()) {
        setStatusMessage(tr("Объектов не найдено"));
        return;
    }

    // При успехе resultImage — уже размеченное изображение;
    // при "ничего не найдено" в цветовом режиме там маска.
    showResult(result.resultImage);

    if (result.match) {
        // Режим шаблона: показываем центр и уверенность совпадения.
        setStatusMessage(tr("Совпадение: центр (%1, %2), уверенность %3")
            .arg(result.match->center.x)
            .arg(result.match->center.y)
            .arg(result.match->score, 0, 'f', 2));
    } else if (result.objects.empty()) {
        QMessageBox::information(this, tr("Поиск объектов"),
            tr("Объекты не найдены. Попробуйте увеличить допуск или "
               "уменьшить минимальную площадь."));
    } else {
        setStatusMessage(tr("Найдено объектов: %1")
            .arg(static_cast<qlonglong>(result.objects.size())));
    }
}

void MainWindow::applyMorphology()
{
    if (workingImage_.empty()) {
        QMessageBox::warning(this, tr("Ошибка"), tr("Сначала загрузите изображение."));
        return;
    }

    // Индексы QComboBox совпадают с порядком enum class MorphOp.
    const MorphOp op = static_cast<MorphOp>(ui->comboMorphOp->currentIndex());
    const int kernel = ui->spinMorphKernel->value();
    const int iterations = ui->spinMorphIterations->value();

    cv::Mat result = processor_.applyMorphology(workingImage_, op, kernel, iterations);
    if (result.empty()) {
        QMessageBox::warning(this, tr("Ошибка"),
            tr("Недопустимые параметры морфологии: ядро=%1, итерации=%2")
                .arg(kernel).arg(iterations));
        return;
    }

    analysisBase_ = result;
    showResult(result);
    setStatusMessage(tr("Морфология: ядро %1x%1, итераций %2")
        .arg(kernel).arg(iterations));
}

// ---------------- Видео ----------------

void MainWindow::openVideo()
{
    const QString path = QFileDialog::getOpenFileName(
        this, tr("Открыть видео"), QString(),
        tr("Видео (*.mp4 *.avi *.mkv *.mov *.wmv *.mpg *.mpeg);;Все файлы (*)"));

    if (path.isEmpty())
        return;

    stopVideoPlayback();
    if (!video_.open(path.toStdString())) {
        QMessageBox::warning(this, tr("Ошибка"),
            tr("Не удалось открыть видео:\n%1\n"
               "Файл может быть повреждён или его кодек не поддерживается.")
               .arg(path));
        setStatusMessage(tr("Ошибка открытия видео"));
        return;
    }

    // Показываем первый кадр; база анализа = этот кадр.
    cv::Mat firstFrame;
    if (!video_.readFrame(firstFrame)) {
        QMessageBox::warning(this, tr("Ошибка"), tr("В видео нет кадров."));
        video_.release();
        return;
    }
    sourceImage_  = firstFrame;
    workingImage_ = firstFrame;
    analysisBase_ = firstFrame;
    videoPath_    = path;
    ui->btnVideoPlay->setEnabled(true);
    ui->btnVideoPlay->setText(tr("Воспроизвести"));
    ui->btnVideoSave->setEnabled(true);
    ui->imageView->setImage(sourceImage_);
    ui->btnSave->setEnabled(true);
    setStatusMessage(tr("Открыто видео: %1 (%2 кадров, %3 fps)")
        .arg(path).arg(video_.frameCount()).arg(video_.fps(), 0, 'f', 1));
}

void MainWindow::toggleVideoPlayback()
{
    if (videoPlaying_) {
        stopVideoPlayback();
        return;
    }
    if (!video_.isOpen()) {
        QMessageBox::warning(this, tr("Ошибка"), tr("Сначала откройте видео."));
        return;
    }

    // Интервал по FPS, но не быстрее ~30 мс на кадр (чтобы GUI успевал).
    const double fps = video_.fps();
    int interval = (fps > 0.0) ? static_cast<int>(1000.0 / fps) : 33;
    if (interval < 10) interval = 10;

    videoPlaying_ = true;
    ui->btnVideoPlay->setText(tr("Пауза"));
    ui->btnVideoPlay->setEnabled(true);
    videoTimer_->start(interval);
    setStatusMessage(tr("Воспроизведение..."));
}

void MainWindow::stopVideoPlayback()
{
    videoTimer_->stop();
    videoPlaying_ = false;
    ui->btnVideoPlay->setText(tr("Воспроизвести"));
}

void MainWindow::onVideoTimer()
{
    cv::Mat frame;
    if (!video_.readFrame(frame)) {
        // Конец видео.
        stopVideoPlayback();
        setStatusMessage(tr("Воспроизведение завершено"));
        return;
    }

    // Обработка кадра: цветовая маска по параметрам панели + объекты.
    // Делаем быстро и без фонового потока — кадры обычно небольшие,
    // а прерывать каждый кадр анализ было бы неудобно.
    showResult(processVideoFrame(frame));
}

// Единая обработка кадра видео — используется и при воспроизведении,
// и при сохранении обработанного видео, чтобы результат был одинаковым.
cv::Mat MainWindow::processVideoFrame(const cv::Mat &frame)
{
    cv::Mat out = frame.clone();
    if (out.channels() != 3)
        return out;

    const int b = ui->spinB->value();
    const int g = ui->spinG->value();
    const int r = ui->spinR->value();
    const int tol = ui->spinTol->value();
    const double minArea = ui->spinMinArea->value();

    cv::Mat mask = processor_.createColorMask(out, b, g, r, tol);
    if (!mask.empty()) {
        std::vector<DetectedObject> objects =
            processor_.detectedObjects(mask, minArea);
        if (!objects.empty())
            out = processor_.drawBoundingBoxes(out, objects);
    }
    return out;
}

// Сохранение видео с применением текущей обработки кадров
// (цветовая маска + рамки найденных объектов).
void MainWindow::saveProcessedVideo()
{
    if (videoPath_.isEmpty() || !video_.isOpen()) {
        QMessageBox::warning(this, tr("Ошибка"),
            tr("Сначала откройте видео."));
        return;
    }
    stopVideoPlayback();

    QString outPath = QFileDialog::getSaveFileName(
        this, tr("Сохранить обработанное видео"), QString(),
        tr("Видео (*.mp4 *.avi);;Все файлы (*)"));
    if (outPath.isEmpty())
        return;

    // Открываем исходный файл заново — поток video_ может быть
    // в произвольной позиции после воспроизведения.
    cv::VideoCapture cap;
    cap.open(videoPath_.toStdString());
    if (!cap.isOpened()) {
        QMessageBox::warning(this, tr("Ошибка"),
            tr("Не удалось открыть исходное видео:\n%1").arg(videoPath_));
        return;
    }

    const int width  = static_cast<int>(cap.get(cv::CAP_PROP_FRAME_WIDTH));
    const int height = static_cast<int>(cap.get(cv::CAP_PROP_FRAME_HEIGHT));
    double fps = cap.get(cv::CAP_PROP_FPS);
    if (fps <= 0.0 || fps > 120.0)
        fps = 25.0;   // некоторые файлы не сообщают FPS — берём типовое значение

    int fourcc = static_cast<int>(cap.get(cv::CAP_PROP_FOURCC));
    cv::VideoWriter writer;
    // Сначала пробуем кодек источника, потом запасные варианты.
    // ВАЖНО: в этой сборке OpenCV 5 нет FFmpeg-бэкенда — запись поддерживается
    // только MJPG (.avi). Если подошёл только MJPG, контейнер должен быть .avi,
    // иначе файл не откроется плеером — поэтому расширение подстраиваем.
    const int candidates[] = { fourcc,
        cv::VideoWriter::fourcc('H', '2', '6', '4'),
        cv::VideoWriter::fourcc('m', 'p', '4', 'v'),
        cv::VideoWriter::fourcc('M', 'J', 'P', 'G') };
    bool opened = false;
    int  openedCodec = -1;
    for (int i = 0; i < 4; ++i) {
        if (candidates[i] == 0)
            continue;
        writer.open(outPath.toStdString(), candidates[i], fps, cv::Size(width, height));
        if (writer.isOpened()) {
            opened = true;
            openedCodec = i;
            break;
        }
    }
    // MJPG работает только в AVI-контейнере: исправляем расширение.
    if (opened && openedCodec == 3 && !outPath.endsWith(".avi")) {
        outPath = outPath + ".avi";
        writer.release();
        writer.open(outPath.toStdString(), candidates[3], fps, cv::Size(width, height));
        opened = writer.isOpened();
    }
    if (!opened) {
        QMessageBox::warning(this, tr("Ошибка"),
            tr("Не удалось создать файл видео.\n"
               "Формат или кодек не поддерживаются."));
        return;
    }

    const int total = static_cast<int>(cap.get(cv::CAP_PROP_FRAME_COUNT));
    int written = 0;
    cv::Mat frame, processed;
    while (cap.read(frame)) {
        processed = processVideoFrame(frame);
        writer.write(processed);
        ++written;
        // Периодически обновляем статус, чтобы GUI не «зависал» визуально.
        if (total > 0 && (written % 50 == 0)) {
            setStatusMessage(tr("Обработано кадров: %1 из %2")
                .arg(written).arg(total));
            QCoreApplication::processEvents();
        }
    }
    writer.release();
    cap.release();

    setStatusMessage(tr("Сохранено обработанное видео: %1 (кадров: %2)")
        .arg(outPath).arg(written));
}