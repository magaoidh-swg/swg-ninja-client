// dxv_fl_unit_test -- the command line of --bloom-ab and the frame lock's switch.  No device, no client install.
#include "CommandLine.h"
#include "WalkReplay.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace
{
    int s_failures = 0;
    void check(bool ok, const char *what)
    {
        std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
        if (!ok)
            ++s_failures;
    }

    bool parse(CommandLine &cl, std::vector<std::string> args)
    {
        std::vector<std::string> storage;
        storage.push_back("SwgClient_r.exe");
        for (size_t i = 0; i < args.size(); ++i)
            storage.push_back(args[i]);
        std::vector<char *> argv;
        for (size_t i = 0; i < storage.size(); ++i)
            argv.push_back(&storage[i][0]);
        return cl.parse(static_cast<int>(argv.size()), argv.data());
    }

    void setLock(const char *value)
    {
        _putenv_s("SWG_REPLAY_FIXED_STEP", value ? value : "");   // an empty value removes the variable on Windows
    }
}

int main()
{
    {
        CommandLine cl;
        check(parse(cl, {"--world-replay", "x.bin", "--screenshot", "x.png"}) && !cl.bloomAb, "--bloom-ab is off by default");
    }
    {
        CommandLine cl;
        check(parse(cl, {"--world-replay", "x.bin", "--screenshot", "x.png", "--cui", "--cui-no-splash", "--bloom-ab"}) && cl.bloomAb && cl.cui && cl.cuiNoSplash, "--bloom-ab is read next to --cui");
    }
    {
        CommandLine cl;
        check(parse(cl, {"--world-replay", "x.bin", "--screenshot", "x.png", "--bloom-ab"}) && cl.bloomAb && !cl.shadowAb && !cl.particleAb, "--bloom-ab does not turn the other A/B switches on");
    }
    {
        CommandLine cl;
        check(parse(cl, {"--world-replay", "x.bin", "--screenshot", "x.png", "--shadow-ab", "--particle-ab"}) && !cl.bloomAb && cl.shadowAb && cl.particleAb, "the other A/B switches do not turn --bloom-ab on");
    }

    setLock(nullptr);
    check(!WalkReplay::fixedStepRequested(), "the lock is off when SWG_REPLAY_FIXED_STEP is unset");
    setLock("0");
    check(!WalkReplay::fixedStepRequested(), "the lock is off with SWG_REPLAY_FIXED_STEP=0");
    setLock("true");
    check(!WalkReplay::fixedStepRequested(), "the lock is off with SWG_REPLAY_FIXED_STEP=true (only 1 asks for it)");
    setLock("1");
    check(WalkReplay::fixedStepRequested(), "the lock is on with SWG_REPLAY_FIXED_STEP=1");
    setLock(nullptr);
    check(!WalkReplay::fixedStepRequested(), "the lock is off again once the variable is removed (read at each call)");

    std::printf("%s\n", s_failures ? "FAILED" : "PASSED");
    return s_failures ? 1 : 0;
}
