// FFmpeg video decoding adapted for Portal 2's IBik interface.
// Reference: https://github.com/nillerusr/source-engine/tree/cf44c39a/video/video_bink, retained in attribution docs.
#ifndef FFMPEG_MOVIE_H
#define FFMPEG_MOVIE_H
#include <memory>
#include "ffmpeg_input.h"
#include <vector>

class FFmpegMovie
{
public:
    FFmpegMovie();
    ~FFmpegMovie();
    bool Open(const char *filename, FFmpegMovieData data = nullptr);
    void Close();
    bool Next();
    bool SeekFrame(int frame);
    int Width() const;
    int Height() const;
    int Frame() const;
    int FrameCount() const;
    double FrameRate() const;
    bool HasAudio() const;
    bool Ended() const;
    const std::vector<unsigned char> &Pixels() const;
private:
    struct State;
    std::unique_ptr<State> state;
    FFmpegMovie(const FFmpegMovie &) = delete;
    FFmpegMovie &operator=(const FFmpegMovie &) = delete;
};
#endif
