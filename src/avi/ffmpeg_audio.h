#ifndef FFMPEG_AUDIO_H
#define FFMPEG_AUDIO_H
#include <memory>
#include "ffmpeg_input.h"
#include <cstdint>

// Pull decoder, separate from the video demuxer so queued audio can run ahead.
// Output is interleaved stereo float PCM at 48 kHz.
class FFmpegAudio
{
public:
    static const int Rate = 48000;
    static const int Channels = 2;
    FFmpegAudio();
    ~FFmpegAudio();
    bool Open(const char *filename, FFmpegMovieData data = nullptr);
    void Close();
    int Read(float *output, int frames);
    bool Seek(double seconds);
    bool Ended() const;
    bool Failed() const;
private:
    struct State;
    std::unique_ptr<State> state;
    bool Decode();
};
#endif
