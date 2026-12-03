#import <Cocoa/Cocoa.h>
#undef MIN
#undef MAX
#define DONT_DEFINE_BOOL
#include "appframework/appframework.h"
#include "appframework/ilaunchermgr.h"
#include "tier0/icommandline.h"
#include "tier1/tier1.h"
#include "tier1/convar.h"
#include "icvar.h"
#include <mach-o/dyld.h>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <unistd.h>

extern void *CreateCCocoaMgr();
extern "C" int ValveCocoaMain(CAppSystemGroup *app);

class WindowApp : public CAppSystemGroup
{
    std::string directory;
    ILauncherMgr *cocoa = NULL;
    bool tier1Connected = false;
public:
    explicit WindowApp(const char *path) : directory(path) {}
    bool Create() override
    {
        cocoa = static_cast<ILauncherMgr *>(CreateCCocoaMgr());
        AddSystem(cocoa, COCOAMGR_INTERFACE_VERSION);
        std::string module = directory + "/libvstdlib.dylib";
        AppSystemInfo_t systems[] = {{module.c_str(), CVAR_INTERFACE_VERSION}, {NULL, NULL}};
        return AddSystems(systems);
    }
    bool PreInit() override
    {
        CreateInterfaceFn factory = GetFactory();
        ConnectTier1Libraries(&factory, 1);
        tier1Connected = true;
        ConVar_Register();
        return true;
    }
    int Main() override
    {
        const bool smoke = CommandLine()->FindParm("-smoke") != 0;
        if (!cocoa->CreateGameWindow("Appframework demo", true, 800, 600) ||
            !cocoa->MakeContextCurrent(cocoa->GetMainContext()))
        {
            std::fprintf(stderr, "Could not create the window and OpenGL context.\n");
            return 1;
        }
        NSWindow *window = nil;
        for (NSWindow *candidate in [NSApp windows])
            if ([[candidate title] isEqualToString:@"Appframework demo"]) window = candidate;
        if (!window || ![window isVisible]) return 1;
        std::printf("OpenGL: %s / %s\n", glGetString(GL_RENDERER), glGetString(GL_VERSION));
        std::puts("Close the window, press Escape, or use Cmd+Q to exit.");
        std::fflush(stdout);
        while (glGetError() != GL_NO_ERROR) {}
        const double start = Plat_FloatTime();
        int frames = 0;
        bool quit = false;
        while (!quit)
        {
            cocoa->PumpWindowsMessageLoop();
            CCocoaEvent events[32];
            int count;
            while ((count = cocoa->GetEvents(events, 32)) > 0)
                for (int i = 0; i < count; ++i)
                    if (events[i].m_EventType == CocoaEvent_AppQuit ||
                        (events[i].m_EventType == CocoaEvent_KeyDown && events[i].m_VirtualKeyCode == 53)) quit = true;
            if (quit) break;
            uint width, height;
            cocoa->DisplayedSize(width, height);
            if (width == 0 || height == 0) { usleep(16000); continue; }
            glViewport(0, 0, width, height);
            glDisable(GL_SCISSOR_TEST);
            glDisable(GL_DEPTH_TEST);
            glDrawBuffer(GL_BACK);
            glReadBuffer(GL_BACK);
            glClearColor(0.08f, 0.10f, 0.14f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
            glMatrixMode(GL_PROJECTION);
            glLoadIdentity();
            const double aspect = static_cast<double>(width) / height;
            glOrtho(-aspect, aspect, -1, 1, -1, 1);
            glMatrixMode(GL_MODELVIEW);
            glLoadIdentity();
            if (!smoke) glRotatef(static_cast<float>((Plat_FloatTime() - start) * 20), 0, 0, 1);
            glBegin(GL_TRIANGLES);
            glColor3f(1.0f, 0.45f, 0.15f); glVertex2f(0, 0.65f);
            glColor3f(0.1f, 0.8f, 0.7f); glVertex2f(-0.65f, -0.5f);
            glColor3f(0.45f, 0.3f, 1.0f); glVertex2f(0.65f, -0.5f);
            glEnd();
            ++frames;
            if (smoke && frames == 3)
            {
                unsigned char corner[4] = {}, center[4] = {};
                glReadPixels(1, 1, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, corner);
                glReadPixels(width / 2, height / 2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, center);
                if (glGetError() != GL_NO_ERROR || corner[0] < 19 || corner[0] > 22 ||
                    corner[1] < 24 || corner[1] > 27 || corner[2] < 34 || corner[2] > 38 ||
                    center[0] < 50 || center[1] < 50 || center[2] < 50)
                {
                    std::fprintf(stderr, "Framebuffer verification failed.\n");
                    return 1;
                }
                std::puts("Verified: visible window and OpenGL triangle framebuffer.");
            }
            [(NSOpenGLContext *)cocoa->GetMainContext() flushBuffer];
            if (smoke && frames == 4)
            {
                if (CommandLine()->FindParm("-quit-via-menu")) [NSApp terminate:nil];
                else [window performClose:nil];
            }
            if (smoke && Plat_FloatTime() - start > 10)
            {
                std::fprintf(stderr, "Native quit event was not received.\n");
                return 1;
            }
            usleep(16000);
        }
        return 0;
    }
    void PostShutdown() override
    {
        if (tier1Connected)
        {
            ConVar_Unregister();
            DisconnectTier1Libraries();
            tier1Connected = false;
        }
    }
    void Destroy() override {}
    bool Closed() const { return cocoa && !cocoa->GetWindowRef() && !cocoa->GetMainContext(); }
};

int main(int argc, char **argv)
{
    CommandLine()->CreateCmdLine(argc, argv);
    if (CommandLine()->FindParm("-help"))
    {
        std::puts("Appframework demo: native window and OpenGL, without the game engine.\n"
                  "  -smoke           Verify rendering and close through the native window button.\n"
                  "  -quit-via-menu   With -smoke, quit through the native application menu instead.");
        return 0;
    }
    char executable[PATH_MAX], resolved[PATH_MAX];
    uint32_t length = sizeof(executable);
    if (_NSGetExecutablePath(executable, &length) != 0 || !realpath(executable, resolved)) return 1;
    std::string directory(resolved);
    directory.resize(directory.find_last_of('/'));
    WindowApp app(directory.c_str());
    int result = ValveCocoaMain(&app);
    if (result == 0 && !app.Closed())
    {
        std::fprintf(stderr, "Window resources survived application shutdown.\n");
        return 1;
    }
    if (result == 0 && CommandLine()->FindParm("-smoke"))
        std::puts("PASS: native application startup, rendering, quit event and cleanup.");
    return result;
}
