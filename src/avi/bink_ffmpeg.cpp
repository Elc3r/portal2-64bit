// Portal 2 IBik adapter for the FFmpeg video-material approach in source-engine.
// Video/audio decoding is real; movie preload remains unsupported.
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

namespace {
class Movie : public ITextureRegenerator
{
public:
    FFmpegMovie decoder;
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
        if (!vtf || vtf->Format() != IMAGE_FORMAT_RGBA8888 ||
            vtf->Width() < decoder.Width() || vtf->Height() < decoder.Height()) return;
        memset(vtf->ImageData(), 0, vtf->ComputeTotalSize());
        for (int y = 0; y < decoder.Height(); ++y)
            memcpy(vtf->ImageData() + y * vtf->RowSizeInBytes(0),
                   decoder.Pixels().data() + static_cast<size_t>(y) * decoder.Width() * 4,
                   decoder.Width() * 4);
    }
    bool Init(const char *name, const char *path, int flags)
    {
        if (!decoder.Open(path)) return false;
        loop = (flags & BIK_LOOP) != 0;
        if (decoder.HasAudio() && !(flags & BIK_NO_AUDIO))
        {
            audio.reset(new MacOSMovieAudio);
            if (!audio->Open(path))
            {
                Warning("VALVE_AVI FFMPEG: audio initialization failed (%d): %s\n", audio->Error(), path);
                return false;
            }
            UpdateVolume();
        }
        int width = 1, height = 1;
        while (width < decoder.Width()) width *= 2;
        while (height < decoder.Height()) height *= 2;
        texture.InitProceduralTexture(name, "VideoCacheTextures", width, height, IMAGE_FORMAT_RGBA8888,
            TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT | TEXTUREFLAGS_NOMIP |
            TEXTUREFLAGS_PROCEDURAL | TEXTUREFLAGS_SINGLECOPY | TEXTUREFLAGS_NOLOD);
        if (!texture || texture->IsError()) return false;
        texture->SetTextureRegenerator(this);
        KeyValues *keys = new KeyValues("UnlitGeneric");
        keys->SetString("$basetexture", texture->GetName());
        keys->SetInt("$nofog", 1);
        keys->SetInt("$ignorez", 1);
        keys->SetInt("$gammacolorread", 0);
        material.Init(name, keys);
        if (!material || material->IsErrorMaterial()) return false;
        texture->Download();
        return true;
    }
    bool Update()
    {
        AUTO_LOCK(mutex);
        if (paused) return true;
        if (audio && audio->Failed())
        { Warning("VALVE_AVI FFMPEG: audio output failed (%d)\n", audio->Error()); return false; }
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
        Warning("VALVE_AVI FFMPEG: video/audio enabled; movie preloading unsupported\n");
        return BaseClass::Init();
    }
    void Shutdown() override
    {
        while (movies.Count()) DestroyMaterial(movies.Head());
        BaseClass::Shutdown();
    }
    BIKMaterial_t CreateMaterial(const char *name, const char *filename, const char *pathID, int flags) override
    {
        if (!name || !*name || !filename || !g_pFullFileSystem || !g_pMaterialSystem) return BIKMATERIAL_INVALID;
        if (flags & BIK_PRELOAD)
        {
            Warning("VALVE_AVI FFMPEG: BIK_PRELOAD unsupported\n");
            return BIKMATERIAL_INVALID;
        }
        char path[MAX_PATH];
        if (!g_pFullFileSystem->RelativePathToFullPath(filename, pathID, path, sizeof(path), FILTER_CULLPACK))
            return BIKMATERIAL_INVALID;
        if (movies.Count() >= BIKMATERIAL_INVALID) return BIKMATERIAL_INVALID;
        char uniqueName[MAX_PATH];
        Q_snprintf(uniqueName, sizeof(uniqueName), "%s_ffmpeg_%d", name, allocations);
        Movie *movie = new Movie;
        if (!movie->Init(uniqueName, path, flags)) { delete movie; return BIKMATERIAL_INVALID; }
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
    bool PrecacheMovie(const char *, const char *) override
    { Warning("VALVE_AVI FFMPEG: PrecacheMovie unsupported\n"); return false; }
    void *GetPrecachedMovie(const char *) override { return nullptr; }
    void EvictPrecachedMovie(const char *) override {} // No cache is created.
    void EvictAllPrecachedMovies() override {}
    void UpdateVolume(BIKMaterial_t h) override { if (Get(h)) Get(h)->UpdateVolume(); }
    bool IsMovieResidentInMemory(BIKMaterial_t) override { return false; }
};
CBikFFmpeg g_BikFFmpeg;
}
EXPOSE_SINGLE_INTERFACE_GLOBALVAR(CBikFFmpeg, IBik, BIK_INTERFACE_VERSION, g_BikFFmpeg);
