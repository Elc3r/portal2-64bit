#include <AudioToolbox/AudioToolbox.h>
#include "macos_movie_audio.h"
#include "ffmpeg_audio.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>

namespace {
double Now()
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
}
struct MacOSMovieAudio::State
{
    FFmpegAudio decoder;
    AudioQueueRef queue = nullptr;
    std::atomic<int> error{0};
    std::atomic<int64_t> queuedFrames{0};
    std::atomic<bool> eof{false};
    bool started = false, paused = false;
    double origin = 0, wallStart = 0, pausedClock = 0;
    mutable double lastClock = 0;
    ~State()
    {
        // Apple guarantees no more callbacks after synchronous disposal returns.
        if (queue) AudioQueueDispose(queue, true);
    }
    static void Callback(void *context, AudioQueueRef, AudioQueueBufferRef buffer)
    { static_cast<State *>(context)->Fill(buffer); }
    void Fill(AudioQueueBufferRef buffer)
    {
        int frames = decoder.Read(static_cast<float *>(buffer->mAudioData),
            buffer->mAudioDataBytesCapacity / (sizeof(float) * FFmpegAudio::Channels));
        if (decoder.Failed()) { error.store(-1); return; }
        eof.store(decoder.Ended());
        buffer->mAudioDataByteSize = frames * FFmpegAudio::Channels * sizeof(float);
        if (frames)
        {
            OSStatus status = AudioQueueEnqueueBuffer(queue, buffer, 0, nullptr);
            if (status) error.store(status);
            else queuedFrames.fetch_add(frames);
        }
    }
};
MacOSMovieAudio::MacOSMovieAudio() = default;
MacOSMovieAudio::~MacOSMovieAudio() = default;
void MacOSMovieAudio::Close()
{
    state.reset();
    filename.clear();
    data.reset();
}
bool MacOSMovieAudio::Open(const char *path, double seconds, FFmpegMovieData bytes)
{
    Close();
    state.reset(new State);
    if (!path || !*path || !state->decoder.Open(path, bytes) ||
        (seconds != 0 && !state->decoder.Seek(seconds)))
    { state->error.store(-2); return false; }
    filename = path;
    data = std::move(bytes);
    State &s = *state;
    s.origin = s.lastClock = s.pausedClock = seconds;
    AudioStreamBasicDescription format = {};
    format.mSampleRate = FFmpegAudio::Rate;
    format.mFormatID = kAudioFormatLinearPCM;
    format.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked;
    format.mBytesPerPacket = format.mBytesPerFrame = sizeof(float) * FFmpegAudio::Channels;
    format.mFramesPerPacket = 1;
    format.mChannelsPerFrame = FFmpegAudio::Channels;
    format.mBitsPerChannel = 32;
    OSStatus status = AudioQueueNewOutput(&format, State::Callback, &s, nullptr, nullptr, 0, &s.queue);
    if (status) { s.error.store(status); return false; }
    for (int i = 0; i < 3; ++i)
    {
        AudioQueueBufferRef buffer = nullptr;
        status = AudioQueueAllocateBuffer(s.queue, 4096 * format.mBytesPerFrame, &buffer);
        if (status) { s.error.store(status); return false; }
        s.Fill(buffer);
        if (s.error.load()) return false;
    }
    return SetVolume(volume);
}
bool MacOSMovieAudio::Start()
{
    if (!state || !state->queue || Failed()) return false;
    State &s = *state;
    if (s.started) return s.paused ? Resume() : true;
    OSStatus status = s.queuedFrames.load() ? AudioQueueStart(s.queue, nullptr) : 0;
    if (status) { s.error.store(status); return false; }
    s.started = true;
    s.wallStart = Now();
    return true;
}
bool MacOSMovieAudio::Pause()
{
    if (!state) return true;
    State &s = *state;
    if (!s.started || s.paused) return !Failed();
    double current = Clock();
    OSStatus status = AudioQueuePause(s.queue);
    if (status) { s.error.store(status); return false; }
    s.paused = true;
    s.pausedClock = current;
    return true;
}
bool MacOSMovieAudio::Resume()
{
    if (!state) return false;
    State &s = *state;
    if (!s.started) return Start();
    if (!s.paused) return !Failed();
    OSStatus status = s.queuedFrames.load() ? AudioQueueStart(s.queue, nullptr) : 0;
    if (status) { s.error.store(status); return false; }
    s.wallStart = Now() - (s.pausedClock - s.origin);
    s.paused = false;
    return true;
}
bool MacOSMovieAudio::Seek(double seconds)
{
    if (!state || filename.empty()) return false;
    MacOSMovieAudio replacement;
    replacement.volume = volume;
    if (!replacement.Open(filename.c_str(), seconds, data)) return false;
    if (state->paused)
        replacement.state->started = replacement.state->paused = true;
    else if (state->started && !replacement.Start())
        return false;
    state = std::move(replacement.state);
    return true;
}
bool MacOSMovieAudio::SetVolume(float value)
{
    volume = std::isfinite(value) ? std::max(0.0f, std::min(value, 1.0f)) : 0;
    if (!state || !state->queue) return true;
    OSStatus status = AudioQueueSetParameter(state->queue, kAudioQueueParam_Volume, volume);
    if (status) state->error.store(status);
    return status == 0;
}
float MacOSMovieAudio::Volume() const
{
    AudioQueueParameterValue actual = volume;
    if (state && state->queue) AudioQueueGetParameter(state->queue, kAudioQueueParam_Volume, &actual);
    return actual;
}
double MacOSMovieAudio::Clock() const
{
    if (!state) return 0;
    State &s = *state;
    if (!s.started) return s.origin;
    if (s.paused) return s.pausedClock;
    double wall = Now() - s.wallStart;
    AudioTimeStamp timestamp = {};
    double clock = s.origin + wall;
    if (AudioQueueGetCurrentTime(s.queue, nullptr, &timestamp, nullptr) == 0 &&
        (timestamp.mFlags & kAudioTimeStampSampleTimeValid))
    {
        clock = s.origin + std::max(0.0, timestamp.mSampleTime) / FFmpegAudio::Rate;
        // Let video continue after the audio tail; its last frame may be later.
        double duration = double(s.queuedFrames.load()) / FFmpegAudio::Rate;
        if (s.eof.load() && wall >= duration && timestamp.mSampleTime + 1 >= s.queuedFrames.load())
            clock = std::max(clock, s.origin + wall);
    }
    s.lastClock = std::max(s.lastClock, clock);
    return s.lastClock;
}
bool MacOSMovieAudio::Failed() const { return Error() != 0; }
bool MacOSMovieAudio::Finished() const
{ return state && state->eof.load() && Clock() >= state->origin + double(state->queuedFrames.load()) / FFmpegAudio::Rate; }
int MacOSMovieAudio::Error() const { return state ? state->error.load() : 0; }
