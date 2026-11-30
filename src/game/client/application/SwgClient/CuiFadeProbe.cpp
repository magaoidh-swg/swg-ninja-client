// CuiFadeProbe.cpp -- see CuiFadeProbe.h.  Test support of the client, not a reconstruction of a function of the original.
#include "CuiFadeProbe.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "Appearance.h"
#include "Clock.h"
#include "CuiWidget3dObjectListViewer.h"
#include "HighFrameRate.h"
#include "Log.h"
#include "Object.h"
#include "SkeletalAppearance2.h"
#include "UIClock.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace
{
    std::string s_path;
    bool s_pathRead = false;
    bool s_started = false;
    bool s_finished = false;
    int s_frame = 0;
    int s_framesAfterFade = -1;                      // counts the frames after the fade ended; -1 while it has not
    LARGE_INTEGER s_frequency = {};
    LARGE_INTEGER s_start = {};

    const int kFramesAfterFade = 10;
    const double kTimeoutMilliseconds = 60000.0;     // an unlimited run at 2000 frames a second needs 32 s for the fade

    unsigned bitsOf(float value)
    {
        unsigned bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        return bits;
    }

    // one line, the file opened and closed again (a run that ends without finish() keeps every line written so far)
    void append(const char *line)
    {
        if (FILE *const file = std::fopen(s_path.c_str(), "a"))
        {
            std::fprintf(file, "%s\n", line);
            std::fclose(file);
        }
    }

    // the preview creature's skeletal appearance (the viewer's last object), or null
    SkeletalAppearance2 *skeletalOf(CuiWidget3dObjectListViewer *viewer)
    {
        Object *const creature = viewer ? viewer->getLastObject() : nullptr;
        Appearance *const appearance = creature ? creature->getAppearance() : nullptr;
        return appearance && appearance->asSkeletalAppearance2() ? static_cast<SkeletalAppearance2 *>(appearance->asSkeletalAppearance2()) : nullptr;
    }

    void finish(const char *why)
    {
        s_finished = true;
        Log::write("CuiFadeProbe: %s after %d frames (%s)", why, s_frame, s_path.c_str());
    }
}

bool CuiFadeProbe::enabled()
{
    if (!s_pathRead)
    {
        s_pathRead = true;
        char buffer[MAX_PATH];
        const DWORD length = GetEnvironmentVariableA("SWG_FADE_PROBE", buffer, MAX_PATH);
        if (length > 0 && length < MAX_PATH)
            s_path = buffer;
    }
    return !s_path.empty();
}

void CuiFadeProbe::reset()
{
    s_started = false;
    s_finished = false;
    s_frame = 0;
    s_framesAfterFade = -1;
}

bool CuiFadeProbe::finished() { return !enabled() || s_finished; }

void CuiFadeProbe::afterDraw(bool avatarPageCurrent, CuiWidget3dObjectListViewer *viewer)
{
    if (!enabled() || s_finished)
        return;
    if (!s_started)
    {
        if (!avatarPageCurrent)
            return;
        s_started = true;
        QueryPerformanceFrequency(&s_frequency);
        QueryPerformanceCounter(&s_start);
        char header[160];
        std::snprintf(header, sizeof(header), "probe=w26_02;freq=%lld;limit=%.3f", static_cast<long long>(s_frequency.QuadPart), static_cast<double>(Clock::getFrameRateLimit()));
        append(header);
        Log::write("CuiFadeProbe: the character selection is up; recording the preview creature's fade into %s", s_path.c_str());
    }
    LARGE_INTEGER now = {};
    QueryPerformanceCounter(&now);
    const double milliseconds = static_cast<double>(now.QuadPart - s_start.QuadPart) * 1000.0 / static_cast<double>(s_frequency.QuadPart);

    int state = -1;
    float fade = 0.0f;
    if (SkeletalAppearance2 *const skeletal = skeletalOf(viewer))
    {
        state = static_cast<int>(skeletal->getFadeState());
        fade = skeletal->getFadeFraction();
    }
    // Above the original's 30 frames a second the viewer alters on the frames of the original's pacing with that frame's time (the UI clock's
    // update sees it as Clock::frameTime, HighFrameRate::beginOriginalPacedUpdate): that is the time the replay through the original handleFade needs.  It is the
    // time the update really used (HighFrameRate::getUiUpdateTime): a frame of the original's pacing whose update reached no UI tick waits for a later real frame,
    // where it is not the frame that ended
    float frameTime = Clock::frameTime();
    if (HighFrameRate::isActive())
    {
        float uiTime = 0.0f;
        if (HighFrameRate::getUiUpdateTime(uiTime))
            frameTime = uiTime;
        else if (HighFrameRate::originalFrameEnded())
            frameTime = HighFrameRate::originalFrameTime();
    }
    char line[320];
    std::snprintf(line, sizeof(line), "frame=%d;t=%.4f;dt=%08x;dts=%.9g;ui=%lu;limit=%.3f;state=%d;fade=%08x;fades=%.9g;page=%d", s_frame, milliseconds, bitsOf(frameTime),
                  static_cast<double>(frameTime), static_cast<unsigned long>(UIClock::gUIClock().GetTime()), static_cast<double>(Clock::getFrameRateLimit()), state,
                  bitsOf(fade), static_cast<double>(fade), avatarPageCurrent ? 1 : 0);
    append(line);
    ++s_frame;

    if (s_framesAfterFade < 0 && state == SkeletalAppearance2::FS_notFading)
        s_framesAfterFade = 0;
    else if (s_framesAfterFade >= 0)
        ++s_framesAfterFade;
    if (s_framesAfterFade >= kFramesAfterFade)
        finish("the fade-in ended");
    else if (milliseconds > kTimeoutMilliseconds)
        finish("timeout (60 s)");
    else if (!avatarPageCurrent)
        finish("the character selection was left");
}
