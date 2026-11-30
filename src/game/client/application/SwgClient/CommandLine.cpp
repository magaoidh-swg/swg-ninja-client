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

    // a malformed command line: stores the message and returns false for the caller to return
    bool reject(std::string &error, const std::string &message)
    {
        error = message;
        return false;
    }
}

bool CommandLine::parse(int argc, char **argv)
{
    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];
        if (arg == "--client")
        {
            if (i + 1 >= argc) return reject(error, "--client requires a directory");
            clientDir = argv[++i];
        }
        else if (arg == "--log-file")
        {
            if (i + 1 >= argc) return reject(error, "--log-file requires a path");
            logFile = absolutePath(argv[++i]);
        }
        else if (arg == "--profile-root")
        {
            if (i + 1 >= argc) return reject(error, "--profile-root requires a directory");
            profileRoot = absolutePath(argv[++i]);
        }
        else if (arg == "--machine-options")
        {
            if (i + 1 >= argc) return reject(error, "--machine-options requires a file, 'defaults' or 'install'");
            const std::string value = argv[++i];
            machineOptions = (value == "defaults" || value == "install") ? value : absolutePath(value.c_str());
            machineOptionsGiven = true;
        }
        else if (arg == "--crash-test")
        {
            if (i + 1 >= argc) return reject(error, "--crash-test requires a kind");
            crashTest = argv[++i];
        }
        else if (arg == "--smoke")
        {
            smoke = true;
            if (i + 1 < argc && argv[i + 1][0] >= '0' && argv[i + 1][0] <= '9') smokeFrames = atoi(argv[++i]);
            if (smokeFrames < 1) smokeFrames = 1;
        }
        else if (arg == "--cui")
            cuiExplicit = true;                // the CUI is the default start-up path; the flag is accepted for old command lines
        else if (arg == "--debug-scene")
            debugScene = true;                 // the pre-CUI debug scene (free camera over the smoke primitive)
        else if (arg == "--cui-no-splash")
            cuiNoSplash = true;
        else if (arg == "--cui-selftest-server")
            cuiSelfTestServer = true;
        else if (arg == "--cui-selftest")
            cuiSelfTest = true;
        else if (arg == "--legacy-login")
        {
            // there is no Win32 credential dialog any more: the flag only logs a retirement note, the CUI login starts as usual
            notes.push_back("--legacy-login: the Win32 login dialog was retired; starting the CUI login (the default)");
        }
        else if (arg == "--login-test" || arg == "--world-test" || arg == "--render" || arg == "--world-seconds" || arg == "--select")
        {
            // LoginFlow / GameSession (the empirical login + world session behind these flags) are gone; GameNetwork is the only transport and the login is the CUI's
            error = arg + " was retired (the client has one network path, GameNetwork): the login is the CUI's and needs no flag";
            return false;
        }
        else if (arg == "--no-input")
            noInput = true;
        else if (arg == "--world-replay")
        {
            if (i + 1 >= argc) return reject(error, "--world-replay requires a capture file");
            worldReplay = absolutePath(argv[++i]);
        }
        else if (arg == "--space-flight")
        {
            if (i + 1 >= argc) return reject(error, "--space-flight requires a zone (space_tatooine ...)");
            spaceFlight = argv[++i];
        }
        else if (arg == "--no-hyperspace")
            noHyperspace = true;
        else if (arg == "--space-target")
            spaceTarget = true;
        else if (arg == "--space-group")
            spaceGroup = true;
        else if (arg == "--screenshot")
        {
            if (i + 1 >= argc) return reject(error, "--screenshot requires a file name");
            screenshot = absolutePath(argv[++i]);
        }
        else if (arg == "--walk")
            walk = true;
        else if (arg == "--shadow-ab")
            shadowAb = true;
        else if (arg == "--particle-ab")
            particleAb = true;
        else if (arg == "--bloom-ab")
            bloomAb = true;
        else if (arg == "--input-script")
            inputScript = true;
        else if (arg == "--target-script")
            targetScript = true;
        else if (arg == "--eye-height")
        {
            if (i + 1 >= argc) return reject(error, "--eye-height requires a number");
            eyeHeight = static_cast<float>(atof(argv[++i]));
        }
        else if (arg == "--camera-xz")
        {
            if (i + 2 >= argc) return reject(error, "--camera-xz requires <x> <z>");
            cameraX = static_cast<float>(atof(argv[++i]));
            cameraZ = static_cast<float>(atof(argv[++i]));
            hasCamera = true;
        }
        else if (arg == "--camera-yaw")
        {
            if (i + 1 >= argc) return reject(error, "--camera-yaw requires degrees");
            cameraYawDegrees = static_cast<float>(atof(argv[++i]));
        }
        else if (arg == "--time-of-day")
        {
            if (i + 1 >= argc) return reject(error, "--time-of-day requires a fraction of the day cycle (0 = dawn)");
            timeOfDay = static_cast<float>(atof(argv[++i]));
            if (timeOfDay < 0.0f || timeOfDay > 1.0f) return reject(error, "--time-of-day must be between 0 and 1");
        }
        else if (arg == "--hold-seconds")
        {
            if (i + 1 >= argc || argv[i + 1][0] < '0' || argv[i + 1][0] > '9') return reject(error, "--hold-seconds requires a number of seconds");
            holdSeconds = static_cast<float>(atof(argv[++i]));
            if (holdSeconds > 600.0f) return reject(error, "--hold-seconds must be 600 or less");
        }
        else if (arg == "--world-frames")
        {
            if (i + 1 >= argc || argv[i + 1][0] < '0' || argv[i + 1][0] > '9') return reject(error, "--world-frames requires a number");
            worldFrames = atoi(argv[++i]);
            if (worldFrames < 1) worldFrames = 1;
        }
        else if (arg == "--frame-rate-limit")
        {
            if (i + 1 >= argc) return reject(error, "--frame-rate-limit requires a number of frames a second, 0 or 'original'");
            const std::string value = argv[++i];
            frameRateLimitGiven = true;
            if (value == "original")
                frameRateLimitOriginal = true;
            else
            {
                if (value.empty() || value[0] < '0' || value[0] > '9') return reject(error, "--frame-rate-limit requires a number of frames a second, 0 or 'original'");
                frameRateLimit = static_cast<float>(atof(value.c_str()));
                if (frameRateLimit > 1000.0f) return reject(error, "--frame-rate-limit must be 1000 or less");
            }
        }
        else if (arg == "-s")
        {
            if (i + 2 >= argc) return reject(error, "-s requires <Section> <key=value>");
            Override o;
            o.section = argv[++i];
            const std::string kv = argv[++i];
            const size_t eq = kv.find('=');
            if (eq == std::string::npos || eq == 0) return reject(error, "-s override must be key=value, got '" + kv + "'");
            o.key = kv.substr(0, eq);
            o.value = kv.substr(eq + 1);
            overrides.push_back(o);
        }
        else
            unknown.push_back(arg);
    }
    if (inputScript && (worldReplay.empty() || !cuiExplicit)) return reject(error, "--input-script needs --cui and --world-replay");
    if (targetScript && (worldReplay.empty() || !cuiExplicit)) return reject(error, "--target-script needs --cui and --world-replay");
    if (targetScript && inputScript) return reject(error, "--target-script cannot be combined with --input-script");
    if (walk && worldReplay.empty()) return reject(error, "--walk needs --world-replay");
    if (!screenshot.empty() && worldReplay.empty() && spaceFlight.empty()) return reject(error, "--screenshot needs --world-replay or --space-flight");
    if (!spaceFlight.empty() && screenshot.empty()) return reject(error, "--space-flight needs --screenshot <png>");
    if (!spaceFlight.empty() && !worldReplay.empty()) return reject(error, "--space-flight cannot be combined with --world-replay");
    if (noHyperspace && spaceFlight.empty()) return reject(error, "--no-hyperspace needs --space-flight");
    if (spaceTarget && spaceFlight.empty()) return reject(error, "--space-target needs --space-flight");
    if (spaceGroup && spaceFlight.empty()) return reject(error, "--space-group needs --space-flight");
    if (!worldReplay.empty() && screenshot.empty()) return reject(error, "--world-replay needs --screenshot <png>");
    if (cuiExplicit && debugScene) return reject(error, "--cui cannot be combined with --debug-scene");
    if (debugScene && !worldReplay.empty()) return reject(error, "--debug-scene cannot be combined with --world-replay");
    // the CUI (splash, login, cluster and character selection) is what runs unless a replay or the debug scene was asked for
    // an explicit --cui together with --world-replay runs the CUI (the live ground HUD) inside the replayed Game loop
    cui = !debugScene && ((worldReplay.empty() && spaceFlight.empty()) || cuiExplicit);

    if (!cui && (cuiSelfTest || cuiSelfTestServer || cuiNoSplash)) return reject(error, "the --cui-* options need the CUI (not --debug-scene / --world-replay without --cui)");
    return true;
}
