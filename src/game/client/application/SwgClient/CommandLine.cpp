#include "CommandLine.h"

#include <cstdlib>
#include <direct.h>

namespace
{
    // the paths of the replay are resolved before --client changes the working directory
    std::string absolutePath(const char *path)
    {
        char buffer[1024];
        return _fullpath(buffer, path, sizeof(buffer)) ? std::string(buffer) : std::string(path);
    }
}

bool CommandLine::parse(int argc, char **argv)
{
    for (int i = 1; i < argc; ++i)
    {
        const std::string a = argv[i];
        if (a == "--client")
        {
            if (i + 1 >= argc) { error = "--client requires a directory"; return false; }
            clientDir = argv[++i];
        }
        else if (a == "--log-file")
        {
            if (i + 1 >= argc) { error = "--log-file requires a path"; return false; }
            logFile = absolutePath(argv[++i]);
        }
        else if (a == "--profile-root")
        {
            if (i + 1 >= argc) { error = "--profile-root requires a directory"; return false; }
            profileRoot = absolutePath(argv[++i]);
        }
        else if (a == "--machine-options")
        {
            if (i + 1 >= argc) { error = "--machine-options requires a file, 'defaults' or 'install'"; return false; }
            const std::string value = argv[++i];
            machineOptions = (value == "defaults" || value == "install") ? value : absolutePath(value.c_str());
            machineOptionsGiven = true;
        }
        else if (a == "--crash-test")
        {
            if (i + 1 >= argc) { error = "--crash-test requires a kind"; return false; }
            crashTest = argv[++i];
        }
        else if (a == "--smoke")
        {
            smoke = true;
            if (i + 1 < argc && argv[i + 1][0] >= '0' && argv[i + 1][0] <= '9') smokeFrames = atoi(argv[++i]);
            if (smokeFrames < 1) smokeFrames = 1;
        }
        else if (a == "--cui")
            cuiExplicit = true;                // the CUI is the default start-up path; the flag is accepted for old command lines
        else if (a == "--debug-scene")
            debugScene = true;                 // the pre-CUI debug scene (free camera over the smoke primitive); kept for smoke runs
        else if (a == "--cui-no-splash")
            cuiNoSplash = true;
        else if (a == "--cui-selftest-server")
            cuiSelfTestServer = true;
        else if (a == "--cui-selftest")
            cuiSelfTest = true;
        else if (a == "--legacy-login")
        {
            // the Win32 credential dialog went with LoginFlow; the flag is a retirement note, the CUI login starts as usual
            notes.push_back("--legacy-login: the Win32 login dialog was retired; starting the CUI login (the default)");
        }
        else if (a == "--login-test" || a == "--world-test" || a == "--render" || a == "--world-seconds" || a == "--select")
        {
            // LoginFlow / GameSession (the empirical login + world session behind these flags) are gone; GameNetwork is the only transport and the login is the CUI's
            error = a + " was retired (the client has one network path, GameNetwork): the login is the CUI's and needs no flag";
            return false;
        }
        else if (a == "--no-input")
            noInput = true;
        else if (a == "--world-replay")
        {
            if (i + 1 >= argc) { error = "--world-replay requires a capture file"; return false; }
            worldReplay = absolutePath(argv[++i]);
        }
        else if (a == "--space-flight")
        {
            if (i + 1 >= argc) { error = "--space-flight requires a zone (space_tatooine ...)"; return false; }
            spaceFlight = argv[++i];
        }
        else if (a == "--no-hyperspace")
            noHyperspace = true;
        else if (a == "--space-target")
            spaceTarget = true;
        else if (a == "--space-group")
            spaceGroup = true;
        else if (a == "--screenshot")
        {
            if (i + 1 >= argc) { error = "--screenshot requires a file name"; return false; }
            screenshot = absolutePath(argv[++i]);
        }
        else if (a == "--walk")
            walk = true;
        else if (a == "--shadow-ab")
            shadowAb = true;
        else if (a == "--particle-ab")
            particleAb = true;
        else if (a == "--input-script")
            inputScript = true;
        else if (a == "--target-script")
            targetScript = true;
        else if (a == "--eye-height")
        {
            if (i + 1 >= argc) { error = "--eye-height requires a number"; return false; }
            eyeHeight = static_cast<float>(atof(argv[++i]));
        }
        else if (a == "--camera-xz")
        {
            if (i + 2 >= argc) { error = "--camera-xz requires <x> <z>"; return false; }
            cameraX = static_cast<float>(atof(argv[++i]));
            cameraZ = static_cast<float>(atof(argv[++i]));
            hasCamera = true;
        }
        else if (a == "--camera-yaw")
        {
            if (i + 1 >= argc) { error = "--camera-yaw requires degrees"; return false; }
            cameraYawDegrees = static_cast<float>(atof(argv[++i]));
        }
        else if (a == "--time-of-day")
        {
            if (i + 1 >= argc) { error = "--time-of-day requires a fraction of the day cycle (0 = dawn)"; return false; }
            timeOfDay = static_cast<float>(atof(argv[++i]));
            if (timeOfDay < 0.0f || timeOfDay > 1.0f) { error = "--time-of-day must be between 0 and 1"; return false; }
        }
        else if (a == "--hold-seconds")
        {
            if (i + 1 >= argc || argv[i + 1][0] < '0' || argv[i + 1][0] > '9') { error = "--hold-seconds requires a number of seconds"; return false; }
            holdSeconds = static_cast<float>(atof(argv[++i]));
            if (holdSeconds > 600.0f) { error = "--hold-seconds must be 600 or less"; return false; }
        }
        else if (a == "--world-frames")
        {
            if (i + 1 >= argc || argv[i + 1][0] < '0' || argv[i + 1][0] > '9') { error = "--world-frames requires a number"; return false; }
            worldFrames = atoi(argv[++i]);
            if (worldFrames < 1) worldFrames = 1;
        }
        else if (a == "--frame-rate-limit")
        {
            if (i + 1 >= argc) { error = "--frame-rate-limit requires a number of frames a second, 0 or 'original'"; return false; }
            const std::string value = argv[++i];
            frameRateLimitGiven = true;
            if (value == "original")
                frameRateLimitOriginal = true;
            else
            {
                if (value.empty() || value[0] < '0' || value[0] > '9') { error = "--frame-rate-limit requires a number of frames a second, 0 or 'original'"; return false; }
                frameRateLimit = static_cast<float>(atof(value.c_str()));
                if (frameRateLimit > 1000.0f) { error = "--frame-rate-limit must be 1000 or less"; return false; }
            }
        }
        else if (a == "-s")
        {
            if (i + 2 >= argc) { error = "-s requires <Section> <key=value>"; return false; }
            Override o;
            o.section = argv[++i];
            const std::string kv = argv[++i];
            const size_t eq = kv.find('=');
            if (eq == std::string::npos || eq == 0) { error = "-s override must be key=value, got '" + kv + "'"; return false; }
            o.key = kv.substr(0, eq);
            o.value = kv.substr(eq + 1);
            overrides.push_back(o);
        }
        else
            unknown.push_back(a);
    }
    if (inputScript && (worldReplay.empty() || !cuiExplicit)) { error = "--input-script needs --cui and --world-replay"; return false; }
    if (targetScript && (worldReplay.empty() || !cuiExplicit)) { error = "--target-script needs --cui and --world-replay"; return false; }
    if (targetScript && inputScript) { error = "--target-script cannot be combined with --input-script"; return false; }
    if (walk && worldReplay.empty()) { error = "--walk needs --world-replay"; return false; }
    if (!screenshot.empty() && worldReplay.empty() && spaceFlight.empty()) { error = "--screenshot needs --world-replay or --space-flight"; return false; }
    if (!spaceFlight.empty() && screenshot.empty()) { error = "--space-flight needs --screenshot <png>"; return false; }
    if (!spaceFlight.empty() && !worldReplay.empty()) { error = "--space-flight cannot be combined with --world-replay"; return false; }
    if (noHyperspace && spaceFlight.empty()) { error = "--no-hyperspace needs --space-flight"; return false; }
    if (spaceTarget && spaceFlight.empty()) { error = "--space-target needs --space-flight"; return false; }
    if (spaceGroup && spaceFlight.empty()) { error = "--space-group needs --space-flight"; return false; }
    if (!worldReplay.empty() && screenshot.empty()) { error = "--world-replay needs --screenshot <png>"; return false; }
    if (cuiExplicit && debugScene) { error = "--cui cannot be combined with --debug-scene"; return false; }
    if (debugScene && !worldReplay.empty()) { error = "--debug-scene cannot be combined with --world-replay"; return false; }
    // the CUI (splash, login, cluster and character selection) is what runs unless a replay or the debug scene was asked for
    // an explicit --cui together with --world-replay runs the CUI (the live ground HUD) inside the replayed Game loop
    cui = !debugScene && ((worldReplay.empty() && spaceFlight.empty()) || cuiExplicit);

    if (!cui && (cuiSelfTest || cuiSelfTestServer || cuiNoSplash)) { error = "the --cui-* options need the CUI (not --debug-scene / --world-replay without --cui)"; return false; }
    return true;
}

