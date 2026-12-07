#ifndef FFMPEG_INPUT_H
#define FFMPEG_INPUT_H
#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>
#include <utility>
extern "C" {
#include <libavformat/avformat.h>
}

// Compressed file bytes shared by the cache, video and independent audio reader.
using FFmpegMovieData = std::shared_ptr<const std::vector<unsigned char>>;
class FFmpegInput
{
    FFmpegMovieData data;
    int64_t position = 0;
    AVIOContext *io = nullptr;
    static int Read(void *opaque, uint8_t *output, int count)
    {
        auto &self = *static_cast<FFmpegInput *>(opaque);
        if (count <= 0) return AVERROR(EINVAL);
        size_t available = self.data->size() - static_cast<size_t>(self.position);
        if (!available) return AVERROR_EOF;
        int bytes = static_cast<int>(std::min(available, static_cast<size_t>(count)));
        std::memcpy(output, self.data->data() + self.position, bytes);
        self.position += bytes;
        return bytes;
    }
    static int64_t Seek(void *opaque, int64_t offset, int whence)
    {
        auto &self = *static_cast<FFmpegInput *>(opaque);
        int64_t size = static_cast<int64_t>(self.data->size());
        if (whence & AVSEEK_SIZE) return size;
        int64_t origin;
        switch (whence & ~AVSEEK_FORCE)
        {
            case SEEK_SET: origin = 0; break;
            case SEEK_CUR: origin = self.position; break;
            case SEEK_END: origin = size; break;
            default: return AVERROR(EINVAL);
        }
        if (offset < -origin || offset > size - origin) return AVERROR(EINVAL);
        return self.position = origin + offset;
    }
public:
    FFmpegInput() = default;
    FFmpegInput(const FFmpegInput &) = delete;
    FFmpegInput &operator=(const FFmpegInput &) = delete;
    // The owning decoder closes AVFormatContext before destroying this reader.
    ~FFmpegInput()
    {
        if (io) { av_freep(&io->buffer); avio_context_free(&io); }
    }
    bool Open(AVFormatContext **format, const char *filename, FFmpegMovieData bytes)
    {
        if (!bytes) return filename && avformat_open_input(format, filename, nullptr, nullptr) >= 0;
        if (bytes->empty() || bytes->size() > INT64_MAX) return false;
        data = std::move(bytes);
        uint8_t *buffer = static_cast<uint8_t *>(av_malloc(32768));
        if (!buffer) return false;
        io = avio_alloc_context(buffer, 32768, 0, this, Read, nullptr, Seek);
        if (!io) { av_free(buffer); return false; }
        *format = avformat_alloc_context();
        if (!*format) return false;
        (*format)->pb = io;
        (*format)->flags |= AVFMT_FLAG_CUSTOM_IO;
        // Probe the bytes; no file is opened for a memory-backed stream.
        return avformat_open_input(format, nullptr, nullptr, nullptr) >= 0;
    }
};
#endif
