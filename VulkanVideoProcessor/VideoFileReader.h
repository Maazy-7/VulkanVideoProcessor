#pragma once

#include <string>

extern "C"
{
#include <libavformat/avformat.h>
#include <libavcodec/bsf.h>
#include <libavutil/error.h>
}


class VideoFileReader 
{
public:
    explicit VideoFileReader(const std::string& filePath);
    ~VideoFileReader();

    bool readPacket(AVPacket* outputPacket);

    int getWidth() const;
    int getHeight() const;
    AVRational getTimeBase() const;
    const AVCodecParameters* getCodecParameters() const;

private:
    void cleanup();
    [[noreturn]] static void throwFFmpegError(const char* operation, int error);

    AVFormatContext* m_formatContext = nullptr;
    AVBSFContext* m_bsfContext = nullptr;
    AVPacket* m_inputPacket = nullptr;

    int m_videoStreamIndex = -1;
    bool m_demuxFinished = false;
    bool m_filterFlushed = false;
};

