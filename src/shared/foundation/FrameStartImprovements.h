// FrameStartImprovements.h -- improvements to the message pump and the x87 control word reads at the start of every frame (Os::update).
//
//
// Two keys of [ClientImprovements] (default 1; [ClientImprovements] enabled=0 turns both off):
//   fastMessagePump  Os::setFastMessagePump (Os.h): a message is taken with one PeekMessage(PM_REMOVE) instead of PeekMessage(PM_NOREMOVE) + GetMessage -- the
//                    same messages in the same order in the same frame, one window system call fewer per message
//   fastFpuControl   X87ControlWordShadow.h: X87::controlWord answers the main thread's reads from an exact shadow instead of an fnstcw call, and an fldcw of the
//                    word in force is left out
// install() is called once by the client's start-up (ClientMain, after SetupSharedFoundation::install) on the main thread; Os::update calls frameBegin() after
// FloatingPointUnit::update and afterPump() after the message pump.  Without install (the tests, the tools) both stay off: the original's paths.
//
// Measurement and test support (environment; nothing of it is on unless set):
//   SWG_W34_04_STATS=<seconds>        a "statistics:" line every <seconds>: the frame and the main thread's CPU time, the pump's time and calls (PeekMessage,
//                                     GetMessage, the window procedure), the messages by kind, the PeekMessage calls over 50 us (each also as a "slow
//                                     PeekMessage" line: its time and how much of it the thread ran), the x87 shadow's counters
//   SWG_W34_04_ALTERNATE=<both|pump|fpu>  the improvement(s) switch off / on at every statistics window (off first): paired A/B windows of one run
//   SWG_W34_04_VERIFY=1               fastFpuControl checks itself instead of saving the work: the shadow is kept exactly as in fast mode but not used, and every
//                                     hardware read of the main thread is compared with it; the statistics lines and the final "verify:" line (ClientMain, at
//                                     the end of the run) carry the counts
#ifndef SWG_SHARED_FOUNDATION_FRAMESTARTIMPROVEMENTS_H
#define SWG_SHARED_FOUNDATION_FRAMESTARTIMPROVEMENTS_H

#include <string>

class ConfigFile;

namespace FrameStartImprovements
{
    struct Settings
    {
        bool improvementsEnabled = false;   // [ClientImprovements] enabled
        bool fastMessagePump = false;       // [ClientImprovements] fastMessagePump (with enabled)
        bool fastFpuControl = false;        // [ClientImprovements] fastFpuControl (with enabled)
        bool verify = false;                // SWG_W34_04_VERIFY=1
        double statisticsSeconds = 0.0;     // SWG_W34_04_STATS
        int alternate = 0;                  // SWG_W34_04_ALTERNATE: 0 none, 1 both, 2 the pump, 3 the x87 shadow
    };

    // the keys (ClientImprovements::isOn) and the environment above
    Settings readSettings(const ConfigFile &config);

    // the calling thread is the main thread: Os and FloatingPointUnit are installed
    void install(const Settings &settings);
    void remove();
    const Settings &getSettings();
    bool isInstalled();

    // "fastMessagePump on, fastFpuControl on" and the measurement switches, for the start-up line
    std::string describe();

    // Os::update: after FloatingPointUnit::update, and after the message pump
    void frameBegin();
    void afterPump();

    // the counts of verify mode for the end of a run ("verify: ..."; empty unless verify mode)
    std::string verifySummary();
}

#endif
