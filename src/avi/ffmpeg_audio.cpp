#include "ffmpeg_audio.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>
extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswresample/swresample.h>
}
struct FFmpegAudio::State
{
    FFmpegInput input;
    AVFormatContext *format = nullptr;
    AVCodecContext *codec = nullptr;
    AVPacket *packet = nullptr;
    AVFrame *frame = nullptr;
    SwrContext *resampler = nullptr;
    int stream = -1;
    bool draining = false, codecEnded = false, ended = false, failed = false;
    size_t cursor = 0;
    std::vector<float> pending;
    ~State()
    {
        swr_free(&resampler);
        av_frame_free(&frame);
        av_packet_free(&packet);
        avcodec_free_context(&codec);
        avformat_close_input(&format);
    }
};
FFmpegAudio::FFmpegAudio() : state(new State) {}
FFmpegAudio::~FFmpegAudio() = default;
void FFmpegAudio::Close() { state.reset(new State); }
bool FFmpegAudio::Open(const char *filename, FFmpegMovieData data)
{
    Close();
    State &s = *state;
    if (!s.input.Open(&s.format, filename, std::move(data)) ||
        avformat_find_stream_info(s.format, nullptr) < 0) { Close(); return false; }
    const AVCodec *decoder = nullptr;
    s.stream = av_find_best_stream(s.format, AVMEDIA_TYPE_AUDIO, -1, -1, &decoder, 0);
    if (s.stream < 0 || !decoder) { Close(); return false; }
    s.codec = avcodec_alloc_context3(decoder);
    if (!s.codec || avcodec_parameters_to_context(s.codec, s.format->streams[s.stream]->codecpar) < 0 ||
        avcodec_open2(s.codec, decoder, nullptr) < 0 || s.codec->sample_rate <= 0 ||
        s.codec->ch_layout.nb_channels <= 0) { Close(); return false; }
    if (s.codec->ch_layout.order == AV_CHANNEL_ORDER_UNSPEC)
        av_channel_layout_default(&s.codec->ch_layout, s.codec->ch_layout.nb_channels);
    AVChannelLayout stereo = AV_CHANNEL_LAYOUT_STEREO;
    if (swr_alloc_set_opts2(&s.resampler, &stereo, AV_SAMPLE_FMT_FLT, Rate,
        &s.codec->ch_layout, s.codec->sample_fmt, s.codec->sample_rate, 0, nullptr) < 0 ||
        swr_init(s.resampler) < 0) { Close(); return false; }
    s.packet = av_packet_alloc();
    s.frame = av_frame_alloc();
    if (!s.packet || !s.frame) { Close(); return false; }
    return true;
}
bool FFmpegAudio::Decode()
{
    State &s = *state;
    if (!s.codec || s.ended || s.failed) return false;
    s.pending.clear();
    s.cursor = 0;
    for (;;)
    {
        int result = s.codecEnded ? AVERROR_EOF : avcodec_receive_frame(s.codec, s.frame);
        if (result == 0 || result == AVERROR_EOF)
        {
            s.codecEnded = result == AVERROR_EOF;
            int capacity = swr_get_out_samples(s.resampler, s.codecEnded ? 0 : s.frame->nb_samples);
            if (capacity < 0 || capacity > Rate * 60) { s.failed = true; return false; }
            s.pending.resize(static_cast<size_t>(capacity) * Channels);
            uint8_t *destination[] = {reinterpret_cast<uint8_t *>(s.pending.data())};
            int converted = swr_convert(s.resampler, destination, capacity,
                s.codecEnded ? nullptr : const_cast<const uint8_t **>(s.frame->extended_data),
                s.codecEnded ? 0 : s.frame->nb_samples);
            av_frame_unref(s.frame);
            if (converted < 0) { s.failed = true; return false; }
            s.pending.resize(static_cast<size_t>(converted) * Channels);
            if (converted) return true;
            if (s.codecEnded) { s.ended = true; return false; }
            continue;
        }
        if (result != AVERROR(EAGAIN) || s.draining) { s.failed = true; return false; }
        do
        {
            av_packet_unref(s.packet);
            result = av_read_frame(s.format, s.packet);
        } while (result >= 0 && s.packet->stream_index != s.stream);
        if (result == AVERROR_EOF)
        {
            s.draining = true;
            if (avcodec_send_packet(s.codec, nullptr) < 0) { s.failed = true; return false; }
        }
        else if (result < 0) { s.failed = true; return false; }
        else
        {
            result = avcodec_send_packet(s.codec, s.packet);
            av_packet_unref(s.packet);
            if (result < 0) { s.failed = true; return false; }
        }
    }
}
int FFmpegAudio::Read(float *output, int frames)
{
    if (!output || frames <= 0) return 0;
    State &s = *state;
    int written = 0;
    while (written < frames)
    {
        if (s.cursor == s.pending.size() && !Decode()) break;
        size_t count = std::min(static_cast<size_t>(frames - written), (s.pending.size() - s.cursor) / Channels);
        memcpy(output + written * Channels, s.pending.data() + s.cursor, count * Channels * sizeof(float));
        s.cursor += count * Channels;
        written += static_cast<int>(count);
    }
    return written;
}
bool FFmpegAudio::Seek(double seconds)
{
    State &s = *state;
    if (!s.codec || !std::isfinite(seconds) || seconds < 0 || seconds > 86400) return false;
    int64_t start = s.format->streams[s.stream]->start_time;
    if (start == AV_NOPTS_VALUE) start = 0;
    if (av_seek_frame(s.format, s.stream, start, AVSEEK_FLAG_BACKWARD) < 0) return false;
    avcodec_flush_buffers(s.codec);
    av_packet_unref(s.packet);
    swr_close(s.resampler);
    if (swr_init(s.resampler) < 0) { s.failed = true; return false; }
    s.draining = s.codecEnded = s.ended = s.failed = false;
    s.pending.clear(); s.cursor = 0;
    int64_t remaining = static_cast<int64_t>(seconds * Rate);
    float scratch[4096 * Channels];
    while (remaining > 0)
    {
        int count = Read(scratch, static_cast<int>(std::min<int64_t>(remaining, 4096)));
        if (!count) return s.ended && !s.failed; // Seeking past the audio tail is silent.
        remaining -= count;
    }
    return true;
}
bool FFmpegAudio::Ended() const { return state->ended; }
bool FFmpegAudio::Failed() const { return state->failed; }
