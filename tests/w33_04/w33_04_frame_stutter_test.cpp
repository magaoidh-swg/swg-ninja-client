// w33_04_frame_stutter_test.cpp -- the measurement of the stutter work, FrameStutter (src/shared/frameStutter/FrameStutter.h).
//
// Checks, with the real performance counter and the real log:
//   * a frame is the time from one beginFrame to the next; frames of known lengths (busy waits of 5 / 60 / 120 / 300 ms) are counted over 50 / 100 / 250 ms in the
//     totals of play, and a loading screen's frames in their own totals;
//   * the steps get the time between their marks, "outside" the time after the last mark; a frame over the threshold gets one "[stutter]" line naming the long step
//     and the scopes (count, time); a frame under it gets none; a loading frame needs 4 times the threshold;
//   * a Scope inside a Scope of the same name is counted and timed once; a Scope on another thread does nothing;
//   * the worst frame's text is kept even under the threshold; the long frame callback gets the frame's window.
#include "FrameStutter.h"
#include "Log.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstdio>
#include <string>
#include <thread>

namespace
{
    int s_failures = 0;
    int s_checks = 0;

    void check(bool condition, const std::string &what)
    {
        ++s_checks;
        if (!condition)
        {
            ++s_failures;
            std::printf("FAIL: %s\n", what.c_str());
        }
    }

    void busy(double milliseconds)
    {
        LARGE_INTEGER frequency, start, now;
        QueryPerformanceFrequency(&frequency);
        QueryPerformanceCounter(&start);
        do
            QueryPerformanceCounter(&now);
        while (static_cast<double>(now.QuadPart - start.QuadPart) * 1000.0 / static_cast<double>(frequency.QuadPart) < milliseconds);
    }

    long long s_callbacks = 0;
    double s_callbackMs = 0.0;
    void onLongFrame(long long begin, long long end, double ms, double, long long)
    {
        ++s_callbacks;
        s_callbackMs = ms;
        if (end <= begin)
            s_callbackMs = -1.0;
    }
}

int main()
{
    char logPath[MAX_PATH];
    GetTempPathA(MAX_PATH, logPath);
    std::string path = std::string(logPath) + "w33_04_frame_stutter_test.log";
    Log::install(path);

    FrameStutter::install(100.0);
    FrameStutter::setLongFrameCallback(&onLongFrame);
    check(FrameStutter::isInstalled() && FrameStutter::getThreshold() == 100.0, "installed with a threshold of 100 ms");

    // frame 1: 5 ms (under every threshold)
    FrameStutter::beginFrame(false);
    busy(5.0);
    FrameStutter::mark(FrameStutter::S_scene);
    // frame 2: 60 ms in the ui step, with two scopes
    FrameStutter::beginFrame(false);
    check(FrameStutter::getLastFrameMs() >= 5.0 && FrameStutter::getLastFrameMs() < 40.0, "frame 1 lasted about 5 ms");
    check(FrameStutter::getLastStepMs(FrameStutter::S_scene) >= 5.0, "frame 1: the scene step has its 5 ms");
    {
        FrameStutter::Scope outer("texture");
        busy(20.0);
        {
            FrameStutter::Scope inner("texture");                    // the same name inside: counted and timed once
            busy(10.0);
        }
        FrameStutter::Scope file("file");
        busy(5.0);
    }
    FrameStutter::count("objectCreate", 3);
    busy(25.0);
    FrameStutter::mark(FrameStutter::S_ui);
    // frame 3: 120 ms (over the threshold) in the draw step
    FrameStutter::beginFrame(false);
    check(FrameStutter::getLastFrameMs() >= 60.0 && FrameStutter::getLastFrameMs() < 95.0, "frame 2 lasted about 60 ms");
    check(FrameStutter::getLastScopeCount("texture") == 1, "frame 2: the nested texture scope counted once");
    check(FrameStutter::getLastScopeMs("texture") >= 30.0 && FrameStutter::getLastScopeMs("texture") < 45.0, "frame 2: the texture scope timed once (30 ms, not 40)");
    check(FrameStutter::getLastScopeMs("file") >= 5.0, "frame 2: the file scope");
    check(FrameStutter::getLastScopeCount("objectCreate") == 3, "frame 2: the count without a time");
    check(FrameStutter::getLastLongLine().empty(), "frame 2 (60 ms) wrote no line (threshold 100)");
    std::thread other([]() {
        FrameStutter::Scope scope("otherThread");
        FrameStutter::count("otherThread", 5);
        busy(2.0);
    });
    other.join();
    busy(120.0);
    FrameStutter::mark(FrameStutter::S_draw);
    busy(1.0);
    // frame 4: a loading frame of 450 ms
    FrameStutter::beginFrame(true);
    check(FrameStutter::getLastFrameMs() >= 120.0, "frame 3 lasted 120 ms or more");
    check(FrameStutter::getLastScopeCount("otherThread") == 0, "a scope and a count on another thread do nothing");
    const std::string line = FrameStutter::getLastLongLine();
    check(line.find("[stutter] frame 3: ") == 0, "frame 3 wrote its line: " + line);
    check(line.find("draw 12") != std::string::npos || line.find("draw 13") != std::string::npos, "the line names the draw step's time: " + line);
    check(line.find("outside") != std::string::npos, "the line names the time after the last mark: " + line);
    check(s_callbacks == 1 && s_callbackMs >= 120.0, "the long frame callback got frame 3's window");
    busy(450.0);
    FrameStutter::mark(FrameStutter::S_loaderCallbacks);
    // frame 5: a loading frame of 150 ms (over the threshold, under 4 times it: no line)
    FrameStutter::beginFrame(true);
    check(FrameStutter::getLastLongLine().find("[stutter] frame 4 (loading): ") == 0, "frame 4 (loading, 450 ms: 4 times the threshold or more) wrote its line: " + FrameStutter::getLastLongLine());
    busy(150.0);
    FrameStutter::beginFrame(false);
    check(FrameStutter::getLastLongLine().find("[stutter] frame 4 ") == 0, "frame 5 (loading, 150 ms) wrote no line");

    const FrameStutter::Totals &play = FrameStutter::getPlayTotals();
    const FrameStutter::Totals &loading = FrameStutter::getLoadingTotals();
    check(play.frames == 3, "3 frames of play counted");
    check(play.over50 == 2 && play.over100 == 1 && play.over250 == 0, "play: 2 over 50 ms, 1 over 100 ms, none over 250 ms");
    check(play.worstFrame == 3 && play.worstMs >= 120.0, "play: the worst frame is frame 3");
    check(play.worstLine.find("[stutter] frame 3: ") == 0, "play: the worst frame's text");
    check(loading.frames == 2 && loading.over50 == 2 && loading.over100 == 2 && loading.over250 == 1, "loading: 2 frames, 1 over 250 ms");
    check(loading.worstFrame == 4, "loading: the worst frame is frame 4");

    FrameStutter::resetTotals();
    check(FrameStutter::getPlayTotals().frames == 0 && FrameStutter::getLoadingTotals().frames == 0, "resetTotals");
    // the worst frame's text is kept under the threshold too
    busy(70.0);
    FrameStutter::beginFrame(false);
    check(FrameStutter::getPlayTotals().worstMs >= 70.0 && FrameStutter::getPlayTotals().worstLine.find("[stutter] frame 6: ") == 0,
          "a 70 ms frame (under the threshold) is the worst with its text");
    FrameStutter::setThreshold(0.0);
    busy(110.0);
    FrameStutter::beginFrame(false);
    check(FrameStutter::getLastLongLine().find("[stutter] frame 4 (loading)") == 0, "threshold 0: no line (the last line is still frame 4's)");
    check(FrameStutter::getPlayTotals().over100 == 1, "threshold 0: still counted");

    FrameStutter::remove();
    Log::remove();
    std::remove(path.c_str());
    std::printf("w33_04_frame_stutter_test: %d checks, %d failures\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
