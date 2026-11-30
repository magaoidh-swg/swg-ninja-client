// w10i_04_commandline_unit_test -- SwgClient's CommandLine (hand-derived expectations: the CUI is the default start-up path).
#include "CommandLine.h"

#include <cstdio>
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
}

int main()
{
    {
        CommandLine cl;
        check(parse(cl, {}) && cl.cui && !cl.debugScene && cl.notes.empty(), "no flags: the CUI starts");
    }
    {
        CommandLine cl;
        check(parse(cl, {"--client", "C:/x", "--smoke", "30"}) && cl.cui && cl.smoke && cl.smokeFrames == 30 && cl.clientDir == "C:/x", "--client / --smoke keep working and run the CUI");
    }
    {
        CommandLine cl;
        check(parse(cl, {"--cui", "--cui-no-splash"}) && cl.cui && cl.cuiNoSplash, "--cui is accepted (old command lines)");
    }
    {
        CommandLine cl;
        check(parse(cl, {"--cui-selftest-server", "--no-input"}) && cl.cui && cl.cuiSelfTestServer && cl.noInput, "the CUI self test options need no --cui");
    }
    {
        CommandLine cl;
        check(parse(cl, {"--debug-scene", "--smoke"}) && !cl.cui && cl.debugScene && cl.smoke, "--debug-scene selects the pre-CUI debug scene");
    }
    {
        CommandLine cl;
        check(!parse(cl, {"--cui", "--debug-scene"}), "--cui and --debug-scene together are an error");
    }
    {
        CommandLine cl;
        check(!parse(cl, {"--debug-scene", "--cui-selftest"}), "a CUI self test cannot run on the debug scene");
    }
    {
        CommandLine cl;
        check(parse(cl, {"--legacy-login"}) && cl.cui && cl.notes.size() == 1 && cl.notes[0].find("retired") != std::string::npos, "--legacy-login: a retirement note and the CUI login (the Win32 dialog no longer exists)");
    }
    {
        const char *const retired[] = {"--login-test", "--world-test", "--render", "--world-seconds", "--select"};
        bool allErrors = true;
        for (size_t i = 0; i < sizeof(retired) / sizeof(retired[0]); ++i)
        {
            CommandLine cl;
            allErrors = allErrors && !parse(cl, {retired[i]}) && cl.error.find("retired") != std::string::npos;
        }
        check(allErrors, "the other retired flags are still command line errors");
    }
    {
        CommandLine cl;
        check(parse(cl, {"--world-replay", "capture.bin", "--screenshot", "shot.png"}) && !cl.cui && !cl.worldReplay.empty(), "--world-replay does not start the CUI");
    }
    {
        CommandLine cl;
        // an explicit --cui with --world-replay runs the CUI (the live ground HUD) inside the replayed Game loop
        check(parse(cl, {"--cui", "--world-replay", "capture.bin", "--screenshot", "shot.png"}) && cl.cui && !cl.worldReplay.empty(), "--cui with --world-replay keeps the CUI on");
    }
    {
        CommandLine cl;
        check(parse(cl, {"--cui", "--cui-no-splash", "--world-replay", "capture.bin", "--screenshot", "shot.png"}) && cl.cui && cl.cuiNoSplash, "--cui --cui-no-splash with --world-replay is accepted (check_hud_replay.py)");
    }
    {
        CommandLine cl;
        check(!parse(cl, {"--world-replay", "capture.bin", "--screenshot", "shot.png", "--cui-no-splash"}), "--cui-no-splash with a replay is an error");
    }
    {
        CommandLine cl;
        check(parse(cl, {"-s", "ClientGraphics", "windowed=1", "--bogus"}) && cl.overrides.size() == 1 && cl.unknown.size() == 1 && cl.cui, "overrides and unknown arguments are unchanged");
    }
    std::printf("%s\n", s_failures == 0 ? "ALL PASSED" : "FAILURES");
    return s_failures == 0 ? 0 : 1;
}
