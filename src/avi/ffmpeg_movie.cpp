// See ffmpeg_movie.h and devtools/valve_avi_ffmpeg_reference.json for provenance.
#include "ffmpeg_movie.h"
#include <cmath>
#include <climits>
extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
}

struct FFmpegMovie::State
{
    FFmpegInput input;
    AVFormatContext *format = nullptr;
    AVCodecContext *codec = nullptr;
    AVPacket *packet = nullptr;
    AVFrame *decoded = nullptr;
    SwsContext *scaler = nullptr;
    int stream = -1, frame = -1, count = 0;
    double rate = 0;
    bool draining = false, audio = false, ended = false;
    std::vector<unsigned char> pixels;
    ~State()
    {
        sws_freeContext(scaler);
        av_frame_free(&decoded);
        av_packet_free(&packet);
        avcodec_free_context(&codec);
        avformat_close_input(&format);
    }
};
FFmpegMovie::FFmpegMovie() : state(new State) {}
FFmpegMovie::~FFmpegMovie() = default;
void FFmpegMovie::Close() { state.reset(new State); }
bool FFmpegMovie::Open(const char *filename, FFmpegMovieData data)
{
    Close();
    State &s = *state;
    if (!s.input.Open(&s.format, filename, std::move(data)) ||
        avformat_find_stream_info(s.format, nullptr) < 0) { Close(); return false; }
    const AVCodec *decoder = nullptr;
    s.stream = av_find_best_stream(s.format, AVMEDIA_TYPE_VIDEO, -1, -1, &decoder, 0);
    if (s.stream < 0 || !decoder) { Close(); return false; }
    AVStream *stream = s.format->streams[s.stream];
    s.codec = avcodec_alloc_context3(decoder);
    if (!s.codec || avcodec_parameters_to_context(s.codec, stream->codecpar) < 0 ||
        s.codec->width <= 0 || s.codec->height <= 0 || s.codec->width > 8192 || s.codec->height > 8192 ||
        avcodec_open2(s.codec, decoder, nullptr) < 0) { Close(); return false; }
    s.packet = av_packet_alloc();
    s.decoded = av_frame_alloc();
    s.rate = av_q2d(av_guess_frame_rate(s.format, stream, nullptr));
    if (!std::isfinite(s.rate) || s.rate <= 0) { Close(); return false; }
    double count = stream->nb_frames;
    if (count <= 0 && stream->duration > 0) count = stream->duration * av_q2d(stream->time_base) * s.rate;
    if (count > 0 && count <= INT_MAX) s.count = static_cast<int>(std::llround(count));
    for (unsigned i = 0; i < s.format->nb_streams; ++i)
        if (s.format->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_AUDIO) s.audio = true;
    if (!s.packet || !s.decoded || !Next()) { Close(); return false; }
    return true;
}
bool FFmpegMovie::Next()
{
    State &s = *state;
    if (!s.codec) return false;
    for (;;)
    {
        int result = avcodec_receive_frame(s.codec, s.decoded);
        if (result == 0)
        {
            // Handle real frame strides/pixel formats, rather than assuming a
            // tightly packed YUV420 buffer as in the older reference decoder.
            s.scaler = sws_getCachedContext(s.scaler, s.decoded->width, s.decoded->height,
                static_cast<AVPixelFormat>(s.decoded->format), Width(), Height(), AV_PIX_FMT_RGBA,
                SWS_BILINEAR | SWS_ACCURATE_RND | SWS_FULL_CHR_H_INT, nullptr, nullptr, nullptr);
            if (!s.scaler) return false;
            s.pixels.resize(static_cast<size_t>(Width()) * Height() * 4);
            uint8_t *destination[] = {s.pixels.data()};
            int stride[] = {Width() * 4};
            int rows = sws_scale(s.scaler, s.decoded->data, s.decoded->linesize, 0,
                                 s.decoded->height, destination, stride);
            av_frame_unref(s.decoded);
            if (rows != Height()) return false;
            ++s.frame;
            return true;
        }
        if (result == AVERROR_EOF) { s.ended = true; return false; }
        if (result != AVERROR(EAGAIN) || s.draining) return false;
        do
        {
            av_packet_unref(s.packet);
            result = av_read_frame(s.format, s.packet);
        } while (result >= 0 && s.packet->stream_index != s.stream);
        if (result < 0)
        {
            if (result != AVERROR_EOF) return false;
            s.draining = true;
            if (avcodec_send_packet(s.codec, nullptr) < 0) return false;
        }
        else
        {
            result = avcodec_send_packet(s.codec, s.packet);
            av_packet_unref(s.packet);
            if (result < 0) return false;
        }
    }
}
bool FFmpegMovie::SeekFrame(int frame)
{
    State &s = *state;
    if (!s.codec || frame < 0 || (s.count && frame >= s.count)) return false;
    // Decode from the beginning for accurate Bink seeking across reference frames.
    int64_t start = s.format->streams[s.stream]->start_time;
    if (start == AV_NOPTS_VALUE) start = 0;
    if (av_seek_frame(s.format, s.stream, start, AVSEEK_FLAG_BACKWARD) < 0) return false;
    avcodec_flush_buffers(s.codec);
    av_packet_unref(s.packet);
    s.draining = false;
    s.ended = false;
    s.frame = -1;
    while (s.frame < frame) if (!Next()) return false;
    return true;
}
int FFmpegMovie::Width() const { return state->codec ? state->codec->width : 0; }
int FFmpegMovie::Height() const { return state->codec ? state->codec->height : 0; }
int FFmpegMovie::Frame() const { return state->frame; }
int FFmpegMovie::FrameCount() const { return state->count; }
double FFmpegMovie::FrameRate() const { return state->rate; }
bool FFmpegMovie::HasAudio() const { return state->audio; }
bool FFmpegMovie::Ended() const { return state->ended; }
const std::vector<unsigned char> &FFmpegMovie::Pixels() const { return state->pixels; }
