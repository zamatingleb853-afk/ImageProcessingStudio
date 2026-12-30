#include "videoprocessor.h"

bool VideoProcessor::open(const std::string& path)
{
    release();
    if (path.empty())
        return false;
    // cv::VideoCapture в OpenCV 5 не бросает исключение при неудаче —
    // просто isOpen() вернёт false.
    m_capture.open(path);
    return m_capture.isOpened();
}

void VideoProcessor::release()
{
    if (m_capture.isOpened())
        m_capture.release();
}

bool VideoProcessor::readFrame(cv::Mat& frame)
{
    if (!m_capture.isOpened())
        return false;
    return m_capture.read(frame);
}

int VideoProcessor::frameCount() const
{
    if (!m_capture.isOpened())
        return 0;
    double n = m_capture.get(cv::CAP_PROP_FRAME_COUNT);
    return n > 0 ? static_cast<int>(n) : 0;
}

double VideoProcessor::fps() const
{
    if (!m_capture.isOpened())
        return 0.0;
    return m_capture.get(cv::CAP_PROP_FPS);
}

std::string VideoProcessor::fourccString() const
{
    if (!m_capture.isOpened())
        return {};
    int fourcc = static_cast<int>(m_capture.get(cv::CAP_PROP_FOURCC));
    //_fourcc_to_str: четыре байта в порядок, читаемый человеком.
    std::string s(4, '\0');
    s[0] = static_cast<char>(fourcc & 0xFF);
    s[1] = static_cast<char>((fourcc >> 8) & 0xFF);
    s[2] = static_cast<char>((fourcc >> 16) & 0xFF);
    s[3] = static_cast<char>((fourcc >> 24) & 0xFF);
    return s;
}

int VideoProcessor::frameWidth() const
{
    if (!m_capture.isOpened())
        return 0;
    return static_cast<int>(m_capture.get(cv::CAP_PROP_FRAME_WIDTH));
}

int VideoProcessor::frameHeight() const
{
    if (!m_capture.isOpened())
        return 0;
    return static_cast<int>(m_capture.get(cv::CAP_PROP_FRAME_HEIGHT));
}