#pragma once
#ifndef VIDEOPROCESSOR_H
#define VIDEOPROCESSOR_H

#include <opencv2/videoio.hpp>
#include <string>

// Тонкая обёртка над cv::VideoCapture: открыть видео, прочитать кадры.
// Ошибки возвращаются как false / пустой Mat — без исключений в GUI.
class VideoProcessor
{
public:
    VideoProcessor() = default;
    ~VideoProcessor() { release(); }

    // Открытие файла. Пустая строка или несуществующий файл -> false.
    bool open(const std::string& path);
    void release();

    bool isOpen() const { return m_capture.isOpened(); }

    // Читает следующий кадр. false — достигнут конец видео.
    bool readFrame(cv::Mat& frame);

    int frameCount() const;   // 0, если файл об этом не сообщает
    double fps() const;
    std::string fourccString() const;

    // Ширина/высота кадра (0, если видео не открыто).
    int frameWidth() const;
    int frameHeight() const;

private:
    cv::VideoCapture m_capture;
};

#endif // VIDEOPROCESSOR_H