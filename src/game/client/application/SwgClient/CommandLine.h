// CommandLine.h -- client command line. The ORIGINAL's CLI conventions are still to be confirmed from analysis; the
// accepted forms below are provisional:
//   --client <dir>            chdir to the install directory before reading swgemu.cfg
//   --smoke [frames]          run startup, render N frames (default 120), shut down, exit 0
//   (default)                 the CUI runs without any flag: splash -> login page -> cluster -> character selection -> world; credentials are typed into the login page
//   --cui                     accepted and ignored (the CUI is the default); an error together with --debug-scene; with --world-replay the CUI and the live
//                             ground HUD run inside the replayed Game loop (<png without extension>.hud.txt describes the HUD)
//   --debug-scene             the pre-CUI debug scene (free camera, smoke primitive, key script) instead of the CUI
//   --legacy-login            there is no Win32 credential dialog any more: prints a retirement note and starts the CUI
//   --cui-no-splash           start the CUI at the login page (no splash)
//   --cui-selftest            with --smoke (20 frames or more): scripted keys and a mouse click on the login page, the text fields are checked (exit 7 on a mismatch)
//   --cui-selftest-server     with --smoke: the whole login against a login server and a connection server on 127.0.0.1 (dummy account; nothing leaves the machine)
//   --no-input                skip SetupClientDirectInput (no DirectInput devices); the scene is still driven through the IoWinManager queue
//   --log-file <path>         the client log (default: SwgClient_recon.log next to the exe); crash reports (.txt / .mdmp) are written next to it
//   --profile-root <dir>      the run's private working directory (ProfileRoot.h): profiles/, the option files, characterlist_*.txt, exitchain_debug.txt and the log
//                             (unless --log-file is given) go there instead of into the install directory; the variable SWG_RECON_PROFILE_ROOT does the same when the option is absent
//   --machine-options <f>     the machine options (swgemu_machineoptions.iff) of the run's profile root: a copy of the file <f>, "defaults" (no file: every option at its
//                             registered default) or "install" (the install's own file).  Without it an automated run's root gets the file named by the
//                             variable SWG_RECON_MACHINE_OPTIONS (same values), else the defaults: an automated run never reads the player's options; an interactive
//                             run with --profile-root keeps the install's file (ProfileRoot.h)
//   --crash-test <kind>       TEST ONLY: deliberately fault right after the crash capture is installed (CrashTestSwitch.h lists the kinds)
//   -s <Section> <key=value>  config override (appended after swgemu.cfg so it wins)
//   (--login-test, --select, --world-test, --world-seconds, --render: retired.  They drove the empirical LoginFlow / GameSession session, which is gone;
//    the client has one network path, GameNetwork, and the login is the CUI's.  Using one of them is a command line error.)
//   --world-replay <capture>  offline: the real Game loop draws the GroundScene built from a captured CmdStartScene + object stream (a *.bin
//                             extract of a packet capture); needs graphics; no network, no credentials
//   --screenshot <png>        with --world-replay: the first frame is written as <png> (and <png without extension>.tga from Graphics::screenShot), a second frame after a
//                             scripted camera rotation as <name>_rotated.png/.tga, and <png>.report.txt describes what was drawn
//   --eye-height <m>          with --world-replay: camera height above the player's position (default 1.7)
//   --world-frames <n>        with --world-replay: frame budget (default 4000)
//   --camera-xz <x> <z>       with --world-replay: the free camera stands at that terrain position (--camera-yaw <degrees> turns it) instead of at the player
//   --walk                   with --world-replay: after the shots the player walks (scripted key events through the IoWinManager): open ground, into an obstacle, a lit cell
//   --target-script           with --cui --world-replay: after the shots a scripted mouse hovers, clicks and opens the radial menu of an object (CuiTargetScript.h) and <png>.target.txt
//   --input-script            with --cui --world-replay: after the shots a scripted keyboard / mouse is fed to the live chain (CuiInputScript.h) and <png>.input.txt
//                             records what it did (check.<name>=0/1); the options the script changes are put back
//   --time-of-day <f>         with --world-replay: pins the time of day to the fraction f (0 .. 1) of the environment cycle (the sky, sun, moons and fog follow)
//   --hold-seconds <s>        with --world-replay: after the shots the scene keeps running for s seconds of game time (at most 600; the HUD keeps updating, e.g. the
//                             radar's 3 second refresh makes a texture of the loaded terrain)
//   --space-flight <zone>     offline: the single player scene of terrain/<zone>.trn (space_tatooine ...), a ship with the pilot seated, a scripted flight, the
//                             jump to hyperspace and the arrival in another zone (SpaceFlightReplay.h); needs --screenshot <png> (the report is <png>.report.txt)
//   --no-hyperspace           with --space-flight: no jump / arrival
//   --space-target            with --space-flight: a second ship ahead that the player looks at (the radar blip, and the target brackets of the cockpit when
//                             -s ClientGame/SpaceTargetBracketOverlay disable=false is given; then <png>_nobrackets.png is the first shot without them)
//                             --cui --space-flight <zone>: the loading screens run (the CUI in the flight's Game loop; a planet first, a zoning to a second planet, the zoning
//                             into <zone>, then the flight and the jump: every loading page is reported in <png>.report.txt)
//   frame-rate-limit <f>  the frame rate limit of the Clock (Clock::limitFrameRate) in frames a second, 0 for none, or "original" for the 30 of
//                             WinMain (ClientFoundationData.h).  Without it an interactive run has the original's 30 and an automated run (--smoke
//                             --world-replay, --space-flight, --crash-test) has none (their frame budgets are sized for that)
#ifndef SWG_SWGCLIENT_COMMANDLINE_H
#define SWG_SWGCLIENT_COMMANDLINE_H

#include <string>
#include <vector>

struct CommandLine
{
    struct Override { std::string section, key, value; };
    std::string clientDir;
    bool smoke = false;
    int smokeFrames = 120;
    bool cui = true;            // run the CUI (splash, login, cluster and character selection); true unless --debug-scene / --world-replay without --cui, computed by parse()
    bool cuiExplicit = false;   // --cui was given
    bool debugScene = false;    // --debug-scene
    std::vector<std::string> notes;   // messages for the log (retired flags that are tolerated)
    bool cuiNoSplash = false;   // --cui-no-splash: with --cui, start at the login page
    bool cuiSelfTest = false;   // --cui-selftest: scripted input on the login page (dummy text; nothing is sent), with --cui --smoke
    bool cuiSelfTestServer = false;   // --cui-selftest-server: the login against loopback servers (see CuiSelfTestServer.h)
    bool noInput = false;       // --no-input: do not install DirectInput (machines without keyboard / mouse devices); the smoke key script still runs
    std::string logFile;         // --log-file <path> (absolute; empty = next to the exe, or in the profile root)
    std::string profileRoot;     // --profile-root <dir> (absolute; empty = none: the install directory is the working directory as in the original)
    std::string machineOptions;  // --machine-options <file | defaults | install> (a file is made absolute): the machine options of a profile root (ProfileRoot.h)
    bool machineOptionsGiven = false;
    std::string crashTest;       // --crash-test <kind> (empty = none)
    std::string worldReplay;     // --world-replay <capture>
    std::string spaceFlight;     // --space-flight <zone>: the offline space flight (SpaceFlightReplay.h): the single player scene of terrain/<zone>.trn with a ship
    bool noHyperspace = false;   // --no-hyperspace (with --space-flight): the flight without the jump and the arrival
    bool spaceTarget = false;    // --space-target (with --space-flight): a second ship as the player's look-at target
    bool spaceGroup = false;     // --space-group (with --space-flight): a group, mission critical objects, enemies and a station around the ship (SpaceFlightReplay.h)
    std::string screenshot;      // --screenshot <png>
    float eyeHeight = 1.7f;
    bool targetScript = false;   // --target-script (with --cui --world-replay): the scripted targeting session (CuiTargetScript.h)
    bool inputScript = false;    // --input-script (with --cui --world-replay): the scripted keyboard (CuiInputScript.h)
    bool shadowAb = false;       // --shadow-ab (with --world-replay): three more shots right after the first one: shadows as set, the same again (noise reference), renderShadows off
    bool bloomAb = false;        // --bloom-ab (with --world-replay, test only): the same three shots, the last one with the bloom switched off (Bloom::setEnabled)
    bool particleAb = false;     // --particle-ab (with --world-replay): the same three shots, the last one with the emitter draw calls suppressed (ClientParticle/skipDrawForTesting)
    bool walk = false;           // --walk (with --world-replay): after the shots the player walks with scripted key events (WalkReplay.h)
    bool hasCamera = false;      // --camera-xz <x> <z>: places the replay's free camera there (the terrain height under it plus the eye height) instead of at the player
    float cameraX = 0.0f, cameraZ = 0.0f;
    float cameraYawDegrees = 0.0f;   // --camera-yaw <degrees>: the heading of that camera (0 = +z)
    float timeOfDay = -1.0f;     // --time-of-day <0..1>: pins the environment of a world replay to that fraction of the day cycle (0 = dawn); -1 keeps the server's time
    int worldFrames = 4000;
    float holdSeconds = 0.0f;    // --hold-seconds <s> (with --world-replay): after the shots the scene keeps running for that much game time (the HUD keeps updating)
    bool frameRateLimitGiven = false;      // --frame-rate-limit <fps | 0 | original>
    bool frameRateLimitOriginal = false;   // "original": the WinMain value (ClientFoundationData::kFrameRateLimit)
    float frameRateLimit = 0.0f;
    std::vector<Override> overrides;
    std::vector<std::string> unknown;
    std::string error;       // non-empty if the command line was malformed

    bool parse(int argc, char **argv);
};

#endif
