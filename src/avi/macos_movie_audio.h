#ifndef MACOS_MOVIE_AUDIO_H
#define MACOS_MOVIE_AUDIO_H
#include <memory>
#include "ffmpeg_input.h"
#include <string>

// Control methods run on the movie's owner thread. AudioQueue's callback owns
// decoding while running; synchronous disposal joins callbacks before seek/close.
class MacOSMovieAudio
{
public:
    MacOSMovieAudio();
    ~MacOSMovieAudio();
    bool Open(const char *filename, double seconds = 0, FFmpegMovieData data = nullptr);
    void Close();
    bool Start();
    bool Pause();
    bool Resume();
    bool Seek(double seconds);
    bool SetVolume(float volume);
    float Volume() const;
    double Clock() const;
    bool Failed() const;
    bool Finished() const;
    int Error() const;
private:
    struct State;
    std::unique_ptr<State> state;
    std::string filename;
    FFmpegMovieData data;
    float volume = 1;
};
#endif
