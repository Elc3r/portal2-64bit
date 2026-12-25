// MP3 stream provider for the native macOS audio backend.
// Based on the minimp3 integration in https://github.com/Elc3r/source-engine.
#include "interface.h"
#include "dbg.h"
#include "vaudio/ivaudio.h"
#include <climits>
#include <algorithm>

#define MINIMP3_IMPLEMENTATION
#include "minimp3_ex.h"

#include "tier0/memdbgon.h"

class CMiniMP3 : public IAudioStream
{
public:
    CMiniMP3() : m_Decoder(), m_IO(), m_Handler(NULL), m_ReadOffset(0), m_ReadError(false) {}
    ~CMiniMP3() override { mp3dec_ex_close(&m_Decoder); }

    bool Init(IAudioStreamEvent *handler)
    {
        if (!handler) return false;
        m_Handler = handler;
        m_IO.read = Read;
        m_IO.read_data = this;
        m_IO.seek = Seek;
        m_IO.seek_data = this;
        // The engine saves compressed byte positions, not decoded sample indices.
        // Avoid scanning an entire streamed sound to build a sample-seek index.
        if (mp3dec_ex_open_cb(&m_Decoder, &m_IO, MP3D_SEEK_TO_BYTE | MP3D_DO_NOT_SCAN)) return false;
        return !m_ReadError && m_Decoder.info.layer == 3 && m_Decoder.info.hz > 0 &&
               (m_Decoder.info.channels == 1 || m_Decoder.info.channels == 2);
    }

    int Decode(void *buffer, unsigned int bytes) override
    {
        if (!buffer || m_ReadError) return 0;
        const unsigned int frameBytes = sizeof(mp3d_sample_t) * m_Decoder.info.channels;
        bytes = (std::min)(bytes, static_cast<unsigned int>(INT_MAX));
        bytes -= bytes % frameBytes;
        return static_cast<int>(mp3dec_ex_read(&m_Decoder, static_cast<mp3d_sample_t *>(buffer),
                                              bytes / sizeof(mp3d_sample_t)) * sizeof(mp3d_sample_t));
    }
    int GetOutputBits() override { return 16; }
    int GetOutputRate() override { return m_Decoder.info.hz; }
    int GetOutputChannels() override { return m_Decoder.info.channels; }
    unsigned int GetPosition() override { return static_cast<unsigned int>(m_Decoder.offset); }
    void SetPosition(unsigned int position) override
    {
        if (position > INT_MAX) return; // StreamRequestData's offset is signed int.
        m_ReadError = false;
        // Zero restarts at the first audio frame, skipping ID3/Xing metadata
        // and applying the same encoder delay as a newly opened decoder.
        const uint64_t target = position ? position : m_Decoder.start_offset;
        if (mp3dec_ex_seek(&m_Decoder, target)) m_ReadError = true;
        m_Decoder.to_skip = position ? 0 : m_Decoder.start_delay;
    }

private:
    static size_t Read(void *buffer, size_t bytes, void *context)
    {
        CMiniMP3 *stream = static_cast<CMiniMP3 *>(context);
        size_t done = 0;
        while (done < bytes && !stream->m_ReadError)
        {
            const int request = static_cast<int>((std::min)(bytes - done,
                static_cast<size_t>(INT_MAX - stream->m_ReadOffset)));
            if (!request) break;
            const int received = stream->m_Handler->StreamRequestData(
                static_cast<unsigned char *>(buffer) + done, request, stream->m_ReadOffset);
            if (received < 0 || received > request) { stream->m_ReadError = true; break; }
            if (!received) break;
            done += received;
            stream->m_ReadOffset += received;
        }
        return done;
    }
    static int Seek(uint64_t position, void *context)
    {
        if (position > INT_MAX) return -1;
        static_cast<CMiniMP3 *>(context)->m_ReadOffset = static_cast<int>(position);
        return 0;
    }
    mp3dec_ex_t m_Decoder;
    mp3dec_io_t m_IO;
    IAudioStreamEvent *m_Handler;
    int m_ReadOffset;
    bool m_ReadError;
};

class CVAudio : public IVAudio
{
public:
    IAudioStream *CreateMP3StreamDecoder(IAudioStreamEvent *handler) override
    {
        CMiniMP3 *stream = new CMiniMP3;
        if (stream->Init(handler)) return stream;
        delete stream;
        return NULL;
    }
    void DestroyMP3StreamDecoder(IAudioStream *stream) override { delete stream; }
    // Portal 2's interface retains these Windows Miles device entry points.
    // macOS uses the existing AudioQueue device; this module only decodes MP3.
    void *CreateMilesAudioEngine() override
    {
        Warning("vaudio_minimp3: Miles audio devices are unavailable; use the native macOS device\n");
        return NULL;
    }
    void DestroyMilesAudioEngine(void *engine) override { Assert(engine == NULL); }
};

// S_Shutdown deletes the provider before unloading its module. Do not expose
// a static singleton (EXPOSE_INTERFACE), whose deletion would be invalid.
static void *CreateVAudio() { return new CVAudio; }
EXPOSE_INTERFACE_FN(CreateVAudio, IVAudio, VAUDIO_INTERFACE_VERSION);
