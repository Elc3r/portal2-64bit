// Portal 2 IBik adapter for the FFmpeg video-material approach in https://github.com/nillerusr/source-engine.
// Compressed movie storage is shared by the preload cache and active readers.
#include "avi/ibik.h"
#include "ffmpeg_movie.h"
#include "macos_movie_audio.h"
#include "filesystem.h"
#include "tier3/tier3.h"
#include "tier1/utllinkedlist.h"
#include "tier1/keyvalues.h"
#include "icvar.h"
#include "materialsystem/imaterialsystem.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/materialsystemutil.h"
#include "materialsystem/itexture.h"
#include "vtf/vtf.h"
#include <cmath>
#include <map>
#include <string>
#include "tier1/utlbuffer.h"

namespace {
class Movie : public ITextureRegenerator
{
public:
    FFmpegMovie decoder;
    FFmpegMovieData data;
    std::unique_ptr<MacOSMovieAudio> audio;
    CTextureReference texture;
    CMaterialReference material;
    CThreadFastMutex mutex;
    bool loop = false, paused = false, first = true, playing = false;
    double deadline = 0, wallStart = 0, origin = 0, pausedTime = 0;
    ~Movie()
    {
        audio.reset(); // Synchronous AudioQueue disposal joins callbacks first.
        material.Shutdown(true);
        if (texture) texture->SetTextureRegenerator(nullptr);
        texture.Shutdown(true);
    }
    void Release() override {} // Embedded in Movie; ownership remains with adapter.
    void RegenerateTextureBits(ITexture *, IVTFTexture *vtf, Rect_t *) override
    {
        AUTO_LOCK(mutex);
        if (!vtf || (vtf->Format() != IMAGE_FORMAT_RGBA8888 && vtf->Format() != IMAGE_FORMAT_BGRA8888) ||
            vtf->Width() < decoder.Width() || vtf->Height() < decoder.Height()) return;
        memset(vtf->ImageData(), 0, vtf->ComputeTotalSize());
        for (int y = 0; y < decoder.Height(); ++y)
        {
            auto src = decoder.Pixels().data() + static_cast<size_t>(y) * decoder.Width() * 4;
            auto dst = vtf->ImageData() + y * vtf->RowSizeInBytes(0);
            if (vtf->Format() == IMAGE_FORMAT_RGBA8888)
                memcpy(dst, src, decoder.Width() * 4);
            else
                for (int x = 0; x < decoder.Width(); ++x, src += 4, dst += 4)
                { dst[0] = src[2]; dst[1] = src[1]; dst[2] = src[0]; dst[3] = src[3]; }
        }
    }
    bool Init(const char *name, const char *path, int flags, FFmpegMovieData bytes)
    {
        data = std::move(bytes);
        if (!decoder.Open(path, data)) return false;
        loop = (flags & BIK_LOOP) != 0;
        if (decoder.HasAudio() && !(flags & BIK_NO_AUDIO))
        {
            audio.reset(new MacOSMovieAudio);
            if (!audio->Open(path, 0, data))
            {
                Warning("VALVE_AVI FFMPEG: audio initialization failed (%d): %s\n", audio->Error(), path);
                return false;
            }
            UpdateVolume();
        }
        texture.InitProceduralTexture(name, "VideoCacheTextures", decoder.Width(), decoder.Height(), IMAGE_FORMAT_BGRA8888,
            TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT | TEXTUREFLAGS_NOMIP |
            TEXTUREFLAGS_PROCEDURAL | TEXTUREFLAGS_SINGLECOPY | TEXTUREFLAGS_NOLOD | TEXTUREFLAGS_EIGHTBITALPHA);
        if (!texture || texture->IsError()) return false;
        texture->SetTextureRegenerator(this);
        KeyValues *keys = new KeyValues("UnlitGeneric");
        keys->SetString("$basetexture", texture->GetName());
        keys->SetInt("$nofog", 1);
        keys->SetInt("$ignorez", 1);
        // FFmpeg outputs display-encoded RGB, as the original Bik shader does.
        // Keep both sampling and output in that space: an sRGB write alone
        // applies gamma a second time and washes out the movie's black levels.
        keys->SetInt("$gammacolorread", 1);
        keys->SetInt("$linearwrite", 1);
        material.Init(name, keys);
        if (!material || material->IsErrorMaterial()) return false;
        material->Refresh();
        texture->Download();
        return true;
    }
    bool Update()
    {
        AUTO_LOCK(mutex);
        if (paused) return true;
        if (audio && audio->Failed())
        { Warning("VALVE_AVI FFMPEG: audio output failed (%d)\n", audio->Error()); return false; }
        // Startup movies call Update every render, without ReadyForSwap.
        // Like BinkWait in the original adapter, retain the current frame
        // until its presentation deadline instead of decoding ahead of audio.
        if (!Ready()) return true;
        if (!playing)
        {
            if (audio && !audio->Start())
            { Warning("VALVE_AVI FFMPEG: audio start failed (%d)\n", audio->Error()); return false; }
            playing = true;
            wallStart = Plat_FloatTime();
        }
        if (!first && !decoder.Next())
        {
            if (!decoder.Ended()) return false;
            if (audio && !audio->Finished())
            { deadline = Clock() + 1.0 / decoder.FrameRate(); return true; }
            if (!loop || !Seek(0)) return false;
        }
        first = false;
        // Catch up after a slow render without slowing the audio timeline.
        while ((decoder.Frame() + 1) / decoder.FrameRate() < Clock())
            if (!decoder.Next()) break;
        texture->Download();
        deadline = (decoder.Frame() + 1) / decoder.FrameRate();
        return true;
    }
    double Clock() const
    {
        if (audio) return audio->Clock();
        if (!playing) return origin;
        return paused ? pausedTime : origin + Plat_FloatTime() - wallStart;
    }
    bool Ready() const { return first || paused || (audio && audio->Failed()) || Clock() >= deadline; }
    bool Seek(int frame)
    {
        if (!decoder.SeekFrame(frame)) return false;
        double seconds = frame / decoder.FrameRate();
        if (audio && !audio->Seek(seconds)) return false;
        origin = pausedTime = deadline = seconds;
        wallStart = Plat_FloatTime();
        first = true;
        texture->Download();
        return true;
    }
    void SetPaused(bool value)
    {
        AUTO_LOCK(mutex);
        if (value == paused) return;
        if (value)
        {
            pausedTime = Clock();
            if (audio && !audio->Pause()) return;
        }
        else
        {
            if (audio && !audio->Resume()) return;
            wallStart = Plat_FloatTime() - (pausedTime - origin);
        }
        paused = value;
    }
    void UpdateVolume()
    {
        if (!audio) return;
        ConVar *master = g_pCVar ? g_pCVar->FindVar("volume") : nullptr;
        ConVar *scale = g_pCVar ? g_pCVar->FindVar("movie_volume_scale") : nullptr;
        audio->SetVolume((master ? master->GetFloat() : 1.0f) * (scale ? scale->GetFloat() : 1.0f));
    }
};

class CBikFFmpeg : public CTier3AppSystem<IBik>
{
    typedef CTier3AppSystem<IBik> BaseClass;
    CUtlLinkedList<Movie *, BIKMaterial_t> movies;
    int allocations = 0;
    CThreadFastMutex cacheMutex;
    std::map<std::string, FFmpegMovieData> cache;
    static std::string CacheKey(const char *filename)
    {
        // Original IBik cache lookup uses a case-insensitive base filename.
        char key[MAX_PATH];
        V_strncpy(key, filename ? filename : "", sizeof(key));
        V_FixSlashes(key);
        V_DefaultExtension(key, ".bik", sizeof(key));
        V_strlower(key);
        return V_UnqualifiedFileName(key);
    }
    FFmpegMovieData Cached(const char *filename)
    {
        if (!filename || !*filename) return nullptr;
        AUTO_LOCK(cacheMutex);
        auto found = cache.find(CacheKey(filename));
        return found == cache.end() ? nullptr : found->second;
    }
    static bool Resolve(const char *filename, const char *pathID, char (&path)[MAX_PATH])
    {
        if (!filename || !*filename || !g_pFullFileSystem) return false;
        char name[MAX_PATH];
        V_strncpy(name, filename, sizeof(name));
        V_FixSlashes(name);
        V_DefaultExtension(name, ".bik", sizeof(name));
        return g_pFullFileSystem->RelativePathToFullPath(name, pathID, path, sizeof(path), FILTER_CULLPACK) != nullptr;
    }
    static FFmpegMovieData ReadMovie(const char *path)
    {
        CUtlBuffer buffer;
        if (!g_pFullFileSystem->ReadFile(path, nullptr, buffer) || buffer.TellPut() <= 0) return nullptr;
        auto begin = static_cast<const unsigned char *>(buffer.Base());
        return std::make_shared<const std::vector<unsigned char>>(begin, begin + buffer.TellPut());
    }

    Movie *Get(BIKMaterial_t h) { return movies.IsValidIndex(h) ? movies[h] : nullptr; }
public:
    bool Connect(CreateInterfaceFn factory) override
    {
        if (!factory || !BaseClass::Connect(factory)) return false;
        if (!g_pFullFileSystem || !g_pMaterialSystem)
        {
            Warning("VALVE_AVI FFMPEG: filesystem and material system required\n");
            return false;
        }
        return true;
    }
    void *QueryInterface(const char *name) override
    { return !strcmp(name, BIK_INTERFACE_VERSION) ? static_cast<IBik *>(this) : nullptr; }
    InitReturnVal_t Init() override
    {
        if (!g_pFullFileSystem || !g_pMaterialSystem) return INIT_FAILED;
        Msg("VALVE_AVI FFMPEG: video/audio and memory preloading enabled\n");
        return BaseClass::Init();
    }
    void Shutdown() override
    {
        while (movies.Count()) DestroyMaterial(movies.Head());
        EvictAllPrecachedMovies();
        BaseClass::Shutdown();
    }
    BIKMaterial_t CreateMaterial(const char *name, const char *filename, const char *pathID, int flags) override
    {
        if (!name || !*name || !filename || !g_pFullFileSystem || !g_pMaterialSystem) return BIKMATERIAL_INVALID;
        char path[MAX_PATH];
        FFmpegMovieData bytes = Cached(filename);
        if (!bytes && !Resolve(filename, pathID, path)) return BIKMATERIAL_INVALID;
        if (bytes) V_strncpy(path, filename, sizeof(path)); // Name is diagnostic only for memory input.
        if (!bytes && (flags & BIK_PRELOAD))
        {
            bytes = ReadMovie(path);
            if (!bytes) return BIKMATERIAL_INVALID;
        }
        if (movies.Count() >= BIKMATERIAL_INVALID) return BIKMATERIAL_INVALID;
        // Replace extension dots so NormalizeTextureName does not strip our unique suffix
        // when multiple screens (e.g. arrival/departure elevators) play the same .bik file.
        char baseName[MAX_PATH];
        V_strncpy(baseName, name, sizeof(baseName));
        V_FixSlashes(baseName, '/');
        for (char *p = baseName; *p; ++p)
            if (*p == '.') *p = '_';
        char uniqueName[MAX_PATH];
        Q_snprintf(uniqueName, sizeof(uniqueName), "%s_ffmpeg_%d", baseName, allocations);
        Movie *movie = new Movie;
        if (!movie->Init(uniqueName, path, flags, bytes)) { delete movie; return BIKMATERIAL_INVALID; }
        ++allocations;
        return movies.AddToTail(movie);
    }
    void DestroyMaterial(BIKMaterial_t h) override
    {
        if (!Get(h)) return;
        // Finish queued texture/render references before deleting the embedded regenerator.
        CMatRenderContextPtr context(g_pMaterialSystem);
        context->Flush(true);
        delete movies[h];
        movies.Remove(h);
    }
    bool Update(BIKMaterial_t h) override { return Get(h) && Get(h)->Update(); }
    bool ReadyForSwap(BIKMaterial_t h) override
    { return Get(h) && Get(h)->Ready(); }
    IMaterial *GetMaterial(BIKMaterial_t h) override
    { if (Get(h)) return Get(h)->material; return nullptr; }
    void GetTexCoordRange(BIKMaterial_t h, float *u, float *v) override
    {
        Movie *m = Get(h);
        if (u) *u = m ? float(m->decoder.Width()) / m->texture->GetActualWidth() : 0;
        if (v) *v = m ? float(m->decoder.Height()) / m->texture->GetActualHeight() : 0;
    }
    void GetFrameSize(BIKMaterial_t h, int *w, int *v) override
    { if (w) *w = Get(h) ? Get(h)->decoder.Width() : 0; if (v) *v = Get(h) ? Get(h)->decoder.Height() : 0; }
    int GetFrameRate(BIKMaterial_t h) override { return Get(h) ? int(std::lround(Get(h)->decoder.FrameRate())) : 0; }
    int GetFrameCount(BIKMaterial_t h) override { return Get(h) ? Get(h)->decoder.FrameCount() : 0; }
    int GetFrame(BIKMaterial_t h) override { return Get(h) ? Get(h)->decoder.Frame() : 0; }
    void SetFrame(BIKMaterial_t h, float frame) override
    {
        Movie *m = Get(h);
        if (!m || !std::isfinite(frame) || frame < 0 || frame >= 2147483647.0f) return;
        AUTO_LOCK(m->mutex);
        if (!m->Seek(static_cast<int>(frame))) Warning("VALVE_AVI FFMPEG: seek failed\n");
    }
    void Pause(BIKMaterial_t h) override { if (Get(h)) Get(h)->SetPaused(true); }
    void Unpause(BIKMaterial_t h) override
    { if (Get(h)) Get(h)->SetPaused(false); }
    int GetGlobalMaterialAllocationNumber() override { return allocations; }
    bool PrecacheMovie(const char *filename, const char *pathID) override
    {
        if (!filename || !*filename) return false;
        if (Cached(filename)) return true;
        char path[MAX_PATH];
        if (!Resolve(filename, pathID, path)) return false;
        FFmpegMovieData bytes = ReadMovie(path);
        if (!bytes) return false;
        AUTO_LOCK(cacheMutex);
        cache.emplace(CacheKey(filename), std::move(bytes));
        return true;
    }
    void *GetPrecachedMovie(const char *filename) override
    {
        FFmpegMovieData bytes = Cached(filename);
        return bytes ? const_cast<unsigned char *>(bytes->data()) : nullptr;
    }
    void EvictPrecachedMovie(const char *filename) override
    {
        AUTO_LOCK(cacheMutex);
        cache.erase(CacheKey(filename));
    }
    void EvictAllPrecachedMovies() override
    {
        AUTO_LOCK(cacheMutex);
        cache.clear(); // Active video/audio readers keep their own shared ownership.
    }
    void UpdateVolume(BIKMaterial_t h) override { if (Get(h)) Get(h)->UpdateVolume(); }
    bool IsMovieResidentInMemory(BIKMaterial_t h) override { return Get(h) && bool(Get(h)->data); }
};
CBikFFmpeg g_BikFFmpeg;
}
EXPOSE_SINGLE_INTERFACE_GLOBALVAR(CBikFFmpeg, IBik, BIK_INTERFACE_VERSION, g_BikFFmpeg);
