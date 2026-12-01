#include "VideoFileReader.h"

#include <stdexcept>
#include <cerrno>

extern "C" 
{
#include <libavutil/error.h>
}

VideoFileReader::VideoFileReader(const std::string& filePath) 
{
    try 
    {
        int result = avformat_open_input(&m_formatContext, filePath.c_str(), nullptr, nullptr);
        if (result < 0) { throwFFmpegError("Failed to open video file", result); }

        result = avformat_find_stream_info(m_formatContext, nullptr);
        if (result < 0) { throwFFmpegError("Failed to retrieve stream information", result); }

        m_videoStreamIndex = av_find_best_stream(m_formatContext, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
        if (m_videoStreamIndex < 0) { throwFFmpegError("Failed to find video stream", m_videoStreamIndex); }

        AVStream* videoStream = m_formatContext->streams[m_videoStreamIndex];

        if (videoStream->codecpar->codec_id != AV_CODEC_ID_H264) 
        {
            throw std::runtime_error("Video stream is not H.264");
        }

        const AVBitStreamFilter* filter = av_bsf_get_by_name("h264_mp4toannexb");
        if (!filter) { throw std::runtime_error("H.264 MP4-to-Annex-B filter unavailable"); }

        result = av_bsf_alloc(filter, &m_bsfContext);
        if (result < 0) { throwFFmpegError("Failed to allocate bitstream filter", result); }

        result = avcodec_parameters_copy(m_bsfContext->par_in, videoStream->codecpar);
        if (result < 0) { throwFFmpegError("Failed to copy codec parameters", result); }

        m_bsfContext->time_base_in = videoStream->time_base;

        result = av_bsf_init(m_bsfContext);
        if (result < 0) { throwFFmpegError("Failed to initialize bitstream filter", result); }

        m_inputPacket = av_packet_alloc();
        if (!m_inputPacket) { throw std::runtime_error("Failed to allocate input packet"); }
    }
    catch (...) 
    {
        cleanup();
        throw;
    }
}

VideoFileReader::~VideoFileReader() 
{
    cleanup();
}

void VideoFileReader::cleanup() 
{
    av_packet_free(&m_inputPacket);
    av_bsf_free(&m_bsfContext);
    avformat_close_input(&m_formatContext);
}

bool VideoFileReader::readPacket(AVPacket* outputPacket) 
{
    if (!outputPacket) { throw std::invalid_argument("Output packet cannot be null"); }

    av_packet_unref(outputPacket);

    while (true) 
    {
        int result = av_bsf_receive_packet(m_bsfContext, outputPacket);

        if (result == 0) { return true; }
        if (result == AVERROR_EOF) { return false; }
        if (result != AVERROR(EAGAIN)) { throwFFmpegError("Failed to receive filtered packet", result); }

        if (m_demuxFinished) 
        {
            if (m_filterFlushed) { return false; }

            result = av_bsf_send_packet(m_bsfContext, nullptr);
            if (result < 0 && result != AVERROR_EOF) { throwFFmpegError("Failed to flush bitstream filter", result); }

            m_filterFlushed = true;
            continue;
        }

        result = av_read_frame(m_formatContext, m_inputPacket);

        if (result == AVERROR_EOF) 
        {
            m_demuxFinished = true;
            continue;
        }

        if (result < 0) { throwFFmpegError("Failed to read packet", result); }

        if (m_inputPacket->stream_index != m_videoStreamIndex) 
        {
            av_packet_unref(m_inputPacket);
            continue;
        }

        result = av_bsf_send_packet(m_bsfContext, m_inputPacket);
        if (result < 0) { throwFFmpegError("Failed to send packet to bitstream filter", result); }
    }
}

[[noreturn]] void VideoFileReader::throwFFmpegError(const char* operation, int error) 
{
    char errorBuffer[AV_ERROR_MAX_STRING_SIZE]{};
    av_strerror(error, errorBuffer, sizeof(errorBuffer));
    throw std::runtime_error(std::string(operation) + ": " + errorBuffer);
}

int VideoFileReader::getWidth() const 
{
    return m_bsfContext->par_out->width;
}

int VideoFileReader::getHeight() const 
{
    return m_bsfContext->par_out->height;
}

AVRational VideoFileReader::getTimeBase() const 
{
    return m_bsfContext->time_base_out;
}

const AVCodecParameters* VideoFileReader::getCodecParameters() const {
    return m_bsfContext->par_out;
}