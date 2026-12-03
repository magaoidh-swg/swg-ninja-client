// ClientMain.cpp -- WinMain of the client (output: SwgClient_r.exe). This is a new binary built from
// this source; it never loads or launches the original exe or its s20x_r.dll plugins.
//
// Startup order (the original WinMain's, as far as it is known): command line -> working directory -> log -> config
// (swgemu.cfg incl. .include chain) -> SetupSharedFoundation (creates the application window through Os::installWindow; Report::install and
// SetupSharedDebug right after it) -> file system (TRE search trees) -> SetupSharedMath -> SetupSharedUtility -> SetupSharedRandom
// (seed time(NULL)) -> SetupSharedObject (with the CustomizationData / TrackingDynamics steps) -> SetupSharedGame / SetupSharedTerrain ->
// SetupSharedPathfinding -> SetupClientAudio -> SetupClientGraphics (Graphics over the recon_s2NN_r.dll plugin, src/client/graphics/core) ->
// IoWinManager / SetupClientDirectInput with the Os deactivate hook -> SetupClientObject -> SetupClientAnimation ->
// SetupClientSkeletalAnimation (complete) -> SetupClientParticle -> ConfigClientGame / GameCamera / GameScene (or, in the world modes,
// SetupClientGame) -> main loop (Os::update message pump + FPU control word, DirectInput::update, IoWinManager::processEvents, camera alter, render,
// present).  Not called by this program: SetupSharedThread::install (SetupSharedFoundation brings the per thread data up instead).  SetupSharedXml
// and SetupSharedLog run at their places.
// Teardown: the ExitChain (SetupSharedFoundation::remove) removes the installed systems in reverse order (graphics included), then
// the window, the file system and the config go away.
//
// Exit codes: 0 ok; 2 bad command line; 3 config; 4 file system; 5 window; 6 graphics; 7 runtime failure.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <direct.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <thread>
#include <fcntl.h>
#include <io.h>

#include "BlueprintTextureRendererSetup.h"
#include "ClientFoundationData.h"
#include "Game.h"
#include "CommandLine.h"
#include "CrashCapture.h"
#include "CrashReportInformation.h"
#include "DebugFlags.h"
#include "CrashTestSwitch.h"
#include "CuiInputScript.h"
#include "CuiTargetScript.h"
#include "FlowProbe.h"
#include "CuiRuntime.h"
#include "GroundHudBindings.h"
#include "ClientGraphicsSetup.h"
#include "ClientMemoryLimit.h"
#include "ClientObjectServices.h"
#include "ClientProceduralTerrainAppearance.h"
#include "Clock.h"
#include "FloatingPointUnit.h"
#include "FrameStartImprovements.h"
#include "ProfileRoot.h"
#include "RuntimeProbe.h"
#include "RuntimeProbeCounters.h"
#include "ConfigClientGame.h"
#include "ConfigClientTextureRenderer.h"
#include "ConfigFile.h"
#include "ClientImprovements.h"   // SWG_CLIENT_IMPROVEMENTS and the [ClientImprovements] log line
#include "SwgCuiCharacterSheet.h" // [ClientImprovements] fastCharacterSheet
#include "UiScale.h"              // [ClientImprovements] uiScale
#include "CuiKeymap.h"
#include "DirectInput.h"
#include "DllExport.h"
#include "FreeCamera.h"
#include "GameCamera.h"
#include "CameraExternals.h"
#include "GameScene.h"
#include "GameNetworkWireLog.h"   // test infrastructure: SWG_RECON_WIRE_LOG
#include "GraphicsApi.h"
#include "IffSource.h"
#include "InputMap.h"
#include "IoWinManager.h"
#include "Log.h"
#include "ObjectExternals.h"
#include "Os.h"
#include "ProceduralTerrainAppearanceTemplate.h"
#include "Audio.h"
#include "AudioBackEnd.h"
#include "AutomatedRunErrorReporting.h"
#include "AudioServices.h"
#include "BasicRangedIntCustomizationVariable.h"
#include "Miles.h"
#include "SetupClientAudio.h"
#include "CustomizationData.h"
#include "PaletteColorCustomizationVariable.h"
#include "SetupClientAnimation.h"
#include "SetupClientDirectInput.h"
#include "SetupClientGame.h"
#include "SetupClientParticle.h"
#include "SetupClientSkeletalAnimationFull.h"
#include "SetupClientTextureRenderer.h"
#include "Report.h"
#include "SetupSharedDebug.h"
#include "SoftwareBlendSkeletalShaderPrimitive.h"
#include "SetupSharedLog.h"
#include "SetupSharedMath.h"
#include "SetupSharedPathfinding.h"
#include "SetupSharedRandom.h"
#include "TrackingDynamics.h"
#include "SetupSharedGame.h"
#include "SetupSharedXml.h"
#include "WorldObjectBindings.h"
#include "SetupSharedTerrain.h"
#include "WalkReplay.h"
#include "WorldReplay.h"
#include "SpaceFlightReplay.h"
#include "MouseCursor.h"
#include "SetupClientObject.h"
#include "SetupSharedFoundation.h"
#include "HighFrameRate.h"
#include "DpiAwareness.h"
#include "UIManager.h"
#include "SetupSharedObjectCore.h"
#include "SmokeDraw.h"
#include "DataTableManager.h"
#include "LocationManager.h"
#include "PooledString.h"
#include "DebugHeapCheck.h"
#include "InstallTimer.h"
#include "MemoryManager.h"
#include "SoundTemplate.h"
#include "SetupSharedUtilityServices.h"
#include "TreeFile.h"
#include "Vector.h"
#include "clientGraphics/Graphics.h"

#include <chrono>
#include <cmath>
#include <string>
#include <vector>
#include "AsynchronousLoaderTreeFile.h"
#include "CachedFileManager.h"

namespace
{
    // TreeFile::cacheFile (which calls SearchCache::addCachedFile) of the client's TreeFile, for CachedFileManager::preloadSomeAssets
    const TreeFile *s_cacheTreeFile = nullptr;
    void cacheFileInTreeFile(const char *fileName)
    {
        if (s_cacheTreeFile)
            s_cacheTreeFile->cacheFile(fileName);
    }

    // NOT in the original (diagnostics): without a console the CRT's stderr goes nowhere, and many libraries report "UNIMPLEMENTED: ..." / warnings there.  The
    // stream is pointed at a pipe whose reader thread writes each line into the log (Log::write is locked), so every such report of a session is kept.
    void captureStderrIntoLog()
    {
        HANDLE readEnd = nullptr;
        HANDLE writeEnd = nullptr;
        if (!CreatePipe(&readEnd, &writeEnd, nullptr, 0))
            return;
        const int fd = _open_osfhandle(reinterpret_cast<intptr_t>(writeEnd), _O_TEXT);
        if (fd < 0 || _dup2(fd, _fileno(stderr)) != 0)
        {
            CloseHandle(readEnd);
            CloseHandle(writeEnd);
            return;
        }
        setvbuf(stderr, nullptr, _IONBF, 0);
        SetStdHandle(STD_ERROR_HANDLE, writeEnd);
        std::thread([readEnd]() {
            char buffer[4096];
            std::string pending;
            DWORD bytesRead = 0;
            while (ReadFile(readEnd, buffer, sizeof(buffer), &bytesRead, nullptr) && bytesRead > 0)
            {
                pending.append(buffer, bytesRead);
                size_t end;
                while ((end = pending.find('\n')) != std::string::npos)
                {
                    std::string line = pending.substr(0, end);
                    if (!line.empty() && line.back() == '\r')
                        line.pop_back();
                    if (!line.empty())
                        Log::write("%s", line.c_str());
                    pending.erase(0, end + 1);
                }
            }
        }).detach();
    }

    // Small asset known to exist in the install (appearance/defaultappearance.msh, 1329 bytes in data_static_mesh_00.tre).
    const char *const kProbeAsset = "appearance/defaultappearance.msh";

    std::string exeDirectory()
    {
        char path[MAX_PATH];
        DWORD n = GetModuleFileNameA(nullptr, path, MAX_PATH);
        std::string s(path, n);
        size_t slash = s.find_last_of("\\/");
        return slash == std::string::npos ? "." : s.substr(0, slash);
    }

    std::string currentDirectory()
    {
        char buf[MAX_PATH];
        return _getcwd(buf, sizeof(buf)) ? buf : "<unknown>";
    }

    // the --screenshot path without its ".png" extension: the name the report files of a run are derived from
    std::string withoutPngExtension(const std::string &path)
    {
        std::string stem = path;
        if (stem.size() > 4 && stem.compare(stem.size() - 4, 4, ".png") == 0)
            stem.resize(stem.size() - 4);
        return stem;
    }

    // WinMain after SetupClientGraphics::install: the hooks DirectInput calls back into.  The screen shot hook of the original does
    // ++screenShotNumber; sprintf("screenShot%04d"); Graphics::screenShot(name)  (the counter is the saved [ClientGraphics] screenShotNumber option,
    // and the name has no underscore -- the format string is "screenShot%04d")
    bool screenShotHook() { return ClientGraphicsSetup::takeScreenShot(); }
    void toggleWindowedModeHook() { Graphics::toggleWindowedMode(); }
    void requestDebugMenuHook() {}                                          // an empty function in the retail client

    // New code, no counterpart in the original: what a per monitor DPI aware window keeps when it moves to a monitor of another scale (DpiAwareness::handleWindowMessage): the back
    // buffer of a windowed device in physical pixels (1); a full screen device's window is left to the device (0); before the device exists the client area it has (-1)
    int dpiClientSize(int &width, int &height)
    {
        width = Graphics::getFrameBufferMaxWidth();
        height = Graphics::getFrameBufferMaxHeight();
        if (width <= 0 || height <= 0)
            return -1;
        return Graphics::isWindowed() ? 1 : 0;
    }
    void dpiReport(const char *text) { Log::write("DpiAwareness: %s", text); }

    // Mount every [SharedFile] searchTree_<sku>_<priority> entry (a higher priority wins; this is the
    // InstallVfs behaviour tested in tests/assets). Paths are relative to the current directory; with a profile root (the working directory is then the
    // private copy that has no archives) a relative path is taken relative to the install directory, installDirectory.
    void mountSearchTrees(const ConfigFile &cfg, TreeFile &vfs, int &mounted, std::vector<std::string> &missing, const std::string &installDirectory)
    {
        const std::vector<ConfigFile::Entry> &es = cfg.entries();
        for (size_t i = 0; i < es.size(); ++i)
        {
            const ConfigFile::Entry &e = es[i];
            if (e.section != "SharedFile" || e.key.compare(0, 11, "searchTree_") != 0) continue;
            int sku = 0, pri = 0;
            if (sscanf(e.key.c_str() + 11, "%d_%d", &sku, &pri) != 2) continue;
            std::string err;
            const std::string path = ProfileRoot::resolveInstallPath(installDirectory, e.value);   // unchanged without a profile root (empty install directory)
            if (vfs.addSearchTree(path, pri, &err)) ++mounted;
            else missing.push_back(path);
        }
    }

    void installDataTableManager() { DataTableManager::install(true); }   // SetupSharedUtility::install step(1)

    // the debug heap checks of the teardown soak (SWG_DEBUG_HEAP_CHECK, Debug builds; not in the original) write into the log
    void heapCheckToLog(const char *line) { Log::write("%s", line); }
    // MemoryManager::report writes through its report function (OutputDebugStringA in the original): here into the log as well
    void memoryReportToLog(const char *text)
    {
        OutputDebugStringA(text);
        std::string line(text ? text : "");
        while (!line.empty() && (line.back() == '\n' || line.back() == '\r'))
            line.pop_back();
        Log::write("%s", line.c_str());
    }

    // the Report log callback (stands in for the LogManager binding of SetupSharedLog): the text is already formatted
    void reportToLog(const char *text)
    {
        std::string line(text ? text : "");
        while (!line.empty() && (line.back() == '\n' || line.back() == '\r'))
            line.pop_back();
        Log::write("Report: %s", line.c_str());
    }

    // SetupSharedObject::install steps of the customization data library (src/shared/customizationData), handed in through SetupSharedObjectCore::Data
    void installCustomizationData()
    {
        CustomizationData::install();                                   // also binds the ObjectExternals create / release hooks
        BasicRangedIntCustomizationVariable::install();
        PaletteColorCustomizationVariable::install();
    }

    // --cui with --world-replay writes the description of the live ground HUD just before the replay detaches its scene
    std::string s_hudReportPath;
    void writeHudReport()
    {
        if (FILE *const hudFile = fopen(s_hudReportPath.c_str(), "w"))
        {
            const std::vector<std::string> hudLines = GroundHudBindings::describeHud();
            for (size_t i = 0; i < hudLines.size(); ++i)
                fprintf(hudFile, "%s\n", hudLines[i].c_str());
            fclose(hudFile);
        }
    }

    // the automated modes (ctest / scripts): no modal dialogs; failures go to stderr and the log
    bool isAutomatedRun(const CommandLine &cl)
    {
        // --crash-test (test only) too: without it the Debug CRT's assertion dialog of the invalid-parameter test (_CrtDbgReport before the
        // invalid parameter handler) waits on the desktop until the test times out
        return cl.smoke || !cl.worldReplay.empty() || !cl.spaceFlight.empty() || !cl.crashTest.empty();
    }

    int fail(int code, bool automated, const std::string &message)
    {
        Log::write("FATAL: %s", message.c_str());
        fprintf(stderr, "SwgClient_r: FATAL: %s\n", message.c_str());
        if (!automated) MessageBoxA(nullptr, message.c_str(), "SwgClient_r (reconstruction skeleton)", MB_OK | MB_ICONERROR);
        return code;
    }
}

static int clientMain(HINSTANCE inst)
{
    CommandLine cl;
    const bool cmdOk = cl.parse(__argc, __argv);
    const bool automated = isAutomatedRun(cl);
    if (automated)
    {
        AutomatedRunErrorReporting::install();
        // Automated smoke/replay modes never acquire real DirectInput devices,
        // activate the test window or alter the real desktop mouse cursor.
        // Scripted IoWin input remains available for the test drivers.
        if (!SetEnvironmentVariableA("SWG_RECON_TEST_HEADLESS", "1"))
        {
            // Fail closed: never continue into window/input setup without the guard.
            std::fprintf(stderr, "SwgClient_r: cannot enable noninteractive test mode\n");
            return 2;
        }
        cl.noInput = true;
    }
    else
    {
        // An interactive launch never runs under the test policy, even when the variable was inherited from the parent (a shell or agent that ran the
        // headless tests): the policy hides the window, suppresses the cursor and the clipboard and refuses fullscreen.
        SetEnvironmentVariableA("SWG_RECON_TEST_HEADLESS", nullptr);
    }

    // A private working directory for this run (ProfileRoot.h): --profile-root <dir>; else, in the automated modes, the variable SWG_RECON_PROFILE_ROOT (a directory, or
    // "none" for no private directory); else, in the automated modes of an install given with --client, a fresh directory of the temp directory that is removed again after a
    // run that ends with exit code 0.  Created / emptied and seeded from the install directory before the log opens, because the log lives in it; a failure is reported once
    // the log is up.  An interactive launch never takes the variable from an inherited environment (like SWG_RECON_TEST_HEADLESS); the crash tests die before they use one.
    ProfileRoot::Result profile;
    bool profileRequested = false;
    bool profileAutomatic = false;
    if (cmdOk)
    {
        std::string requested = cl.profileRoot;
        bool none = false;
        if (requested.empty() && automated)
        {
            char value[1024];
            const DWORD length = GetEnvironmentVariableA(ProfileRoot::kEnvironmentVariable, value, sizeof(value));
            if (length > 0 && length < sizeof(value))
            {
                if (_stricmp(value, "none") == 0)
                    none = true;
                else
                    requested = ProfileRoot::absolutePath(value);
            }
        }
        if (requested.empty() && automated && !none && !cl.clientDir.empty() && cl.crashTest.empty())
        {
            requested = ProfileRoot::automaticRootPath();
            profileAutomatic = !requested.empty();
            if (profileAutomatic)
                ProfileRoot::removeStaleRoots(requested.substr(0, requested.find_last_of('\\')), 24);      // the roots of earlier runs that failed or were killed
        }
        if (!requested.empty())
        {
            profileRequested = true;
            // An automated run's root never gets the install's (the player's) machine options unless asked for: --machine-options, else the variable
            // SWG_RECON_MACHINE_OPTIONS, else the defaults.  An interactive run with --profile-root is seeded with the install's file unless --machine-options
            // says otherwise (ProfileRoot.h)
            std::string machineOptionsValue = cl.machineOptions;
            if (!cl.machineOptionsGiven && automated)
            {
                char value[1024];
                const DWORD length = GetEnvironmentVariableA(ProfileRoot::kMachineOptionsEnvironmentVariable, value, sizeof(value));
                if (length > 0 && length < sizeof(value))
                    machineOptionsValue = value;
            }
            else if (!cl.machineOptionsGiven)
                machineOptionsValue = "install";
            profile = ProfileRoot::prepare(cl.clientDir.empty() ? currentDirectory() : ProfileRoot::absolutePath(cl.clientDir), requested,
                                           ProfileRoot::machineOptionsFromValue(machineOptionsValue));
            if (profile.ok && profileAutomatic)
                ProfileRoot::removeRootWhenDone(profile.root);
        }
    }

    // Log next to the exe (NOT in the client directory); in the profile root when there is one.
    const std::string exeDir = exeDirectory();
    const std::string logPath = !cl.logFile.empty() ? cl.logFile : (profile.ok ? profile.root : exeDir) + "\\SwgClient_recon.log";
    // the log of the previous run survives one more run (a crash must not erase its own evidence by the next start truncating the log)
    MoveFileExA(logPath.c_str(), (logPath + ".previous").c_str(), MOVEFILE_REPLACE_EXISTING);
    Log::install(logPath);
    // stderr always goes into the log (captureStderrIntoLog); with a parent console the log is echoed there through its own stream
    if (AttachConsole(ATTACH_PARENT_PROCESS))
    {
        if (FILE *const console = fopen("CONOUT$", "w"))
        {
            setvbuf(console, nullptr, _IONBF, 0);
            Log::setEchoFile(console);
        }
    }
    captureStderrIntoLog();
    Log::write("SwgClient_r (reconstruction skeleton, INCOMPLETE) starting; exe dir %s", exeDir.c_str());
    // Never crash silently.  The original installs SetUnhandledExceptionFilter(ExceptionHandler) as the first step of SetupSharedFoundation::install
    // here it is the first step of the program, so that everything after the log is covered: the filter, std::terminate / abort / purecall / invalid
    // parameter handlers and the trace of every ExitProcess / TerminateProcess (see CrashCapture.h).  Reports go next to the log.
    {
        CrashCapture::Options crashOptions;
        crashOptions.logPath = logPath.c_str();
        crashOptions.writeMiniDump = true;      // SetupSharedFoundation::Data +0x1c
        CrashCapture::install(crashOptions);
        const int exitHooks = CrashCapture::hookProcessExit();
        Log::write("CrashCapture: installed (unhandled exception filter, terminate / abort / purecall / invalid parameter handlers, %d ExitProcess / TerminateProcess imports traced); reports go to %s",
                   exitHooks, logPath.c_str());
    }
    // the MemoryManager limit WinMain set before this function (ClientMemoryLimit) and the debug heap checks of the teardown soak
    Log::write("MemoryManager: limit %d MB (%s; Game collects the template caches above 9/10 of it), byte counter %s", MemoryManager::getLimit(),
               MemoryManager::isLimitSet() ? "set by SWGCLIENT_MEMORY_SIZE_MB or the physical memory" : "not set",
               MemoryManager::isCounting() ? "counting" : "not counting");
    MemoryManager::setReportFunction(&memoryReportToLog);
    InstallTimer::setMemoryUsageSource(&MemoryManager::getCurrentNumberOfBytesAllocated);   // InstallTimer read
    DebugHeapCheck::setOutput(&heapCheckToLog);
    DebugHeapCheck::install(getenv("SWG_DEBUG_HEAP_CHECK"));
    // the "[perf]" run time probe (frame time, memory, address space, handles, threads, object / UI / listener counts every SWG_PERF_PROBE_SECONDS, default 60)
    RuntimeProbeCounters::install(automated);
    // the Windows heap of the process -- a debugger that starts the client without _NO_DEBUG_HEAP=1 gives it the debug heap, which makes the scene
    // teardowns and the shutdown many times slower than the original's (RuntimeHeapState.cpp)
    RuntimeProbe::logHeapState();
    if (!cmdOk) return fail(2, automated, "command line: " + cl.error);
    if (profileRequested)
    {
        if (!profile.ok)
            return fail(2, automated, "profile root: " + profile.error);
        Log::write("ProfileRoot: %s (install directory %s): %u files in %u directories (%llu bytes) seeded%s%s%s", profile.root.c_str(), profile.installDirectory.c_str(), profile.filesCopied,
                   profile.directoriesCopied, profile.bytesCopied, profile.reset ? ", the content of an earlier run was removed" : "", profile.skippedLinks ? ", links skipped" : "",
                   profileAutomatic ? "; automatic root of this run (removed after a run that ends with exit code 0, kept otherwise)" : "");
        Log::write("ProfileRoot: machine options: %s", profile.machineOptions.c_str());
    }
    else if (cl.machineOptionsGiven)
        Log::write("CommandLine: --machine-options is ignored without a profile root (the working directory's %s is read)", ProfileRoot::kMachineOptionsFileName);
    for (size_t i = 0; i < cl.notes.size(); ++i) Log::write("CommandLine: %s", cl.notes[i].c_str());
    for (size_t i = 0; i < cl.unknown.size(); ++i) Log::write("CommandLine: ignoring unrecognised argument '%s'", cl.unknown[i].c_str());
    // Test infrastructure, not in the original: SWG_RECON_WIRE_LOG=<file> records every message the client sends -- what its connections
    // hand to Connection::send, what GameNetwork::send drops without a connection, the scripted replays' controller messages (name, size, digest;
    // GameNetworkWireLog.h) -- for the x86 / x64 wire parity test; only in a run that cannot reach a real server
    if (const char *wireLog = getenv("SWG_RECON_WIRE_LOG"))
    {
        if (wireLog[0] && (!cl.worldReplay.empty() || !cl.spaceFlight.empty() || cl.cuiSelfTestServer))
        {
            const std::string wirePath = ProfileRoot::absolutePath(wireLog);
            if (GameNetworkWireLog::open(wirePath.c_str()))
                Log::write("WireLog: the outgoing messages are recorded in %s", wirePath.c_str());
            else
                Log::write("WireLog: cannot create %s", wirePath.c_str());
        }
        else if (wireLog[0])
            Log::write("WireLog: SWG_RECON_WIRE_LOG ignored: only an offline run records (--world-replay, --space-flight, --cui-selftest-server)");
    }

    if (!cl.crashTest.empty())
    {
        if (!CrashTestSwitch::isKnownKind(cl.crashTest))
            return fail(2, automated, "--crash-test: unknown kind '" + cl.crashTest + "'");
        CrashTestSwitch::trigger(cl.crashTest);      // faults on purpose (test only); does not return
    }

    // Working directory: --client <dir> if given, else CWD (the original is launched from the install directory).
    if (!cl.clientDir.empty() && _chdir(cl.clientDir.c_str()) != 0)
        return fail(2, automated, "cannot change directory to --client " + cl.clientDir);
    const std::string installDirectory = currentDirectory();
    if (profile.ok)
    {
        // from here on every relative path (profiles/, the option files, the loose files of the TreeFile, the plugin's DLLs) is the run's own copy
        if (_chdir(profile.root.c_str()) != 0)
            return fail(2, automated, "cannot change directory to the profile root " + profile.root);
        ProfileRoot::setActiveRoot(profile.root);
        Log::write("Working directory: %s (profile root; install directory %s)", currentDirectory().c_str(), installDirectory.c_str());
    }
    else
        Log::write("Working directory: %s", currentDirectory().c_str());

    // ---- config ----
    ConfigFile config;
    if (!config.load("swgemu.cfg"))
        return fail(3, automated, "cannot open swgemu.cfg in " + currentDirectory() + " (use --client <install dir>)");
    // SWG_CLIENT_IMPROVEMENTS=0 / 1 sets [ClientImprovements] enabled for this run (the test suite's improvements-off pass); a -s
    // ClientImprovements override on the command line, loaded below, still decides
    if (const char improvementsSwitch = ClientImprovements::applyEnvironmentSwitch(config))
        Log::write("Config override: [ClientImprovements] enabled=%c (%s)", improvementsSwitch, ClientImprovements::cms_environmentSwitch);
    // SWG_CLIENT_FRAME_RATE_LIMIT=<n|auto> sets [ClientImprovements] frameRateLimit the same way (a test suite's frameRateLimit=30 pass)
    {
        const std::string frameRateLimitSwitch = ClientImprovements::applyEnvironmentValue(config, ClientImprovements::cms_frameRateLimitSwitch, "frameRateLimit");
        if (!frameRateLimitSwitch.empty())
            Log::write("Config override: [ClientImprovements] frameRateLimit=%s (%s)", frameRateLimitSwitch.c_str(), ClientImprovements::cms_frameRateLimitSwitch);
    }
    for (size_t i = 0; i < cl.overrides.size(); ++i)
    {
        const CommandLine::Override &o = cl.overrides[i];
        config.loadString("[" + o.section + "]\n" + o.key + "=" + o.value + "\n", ".", "<command line>");
        // never log a credential given on the command line (e.g. -s ClientGame loginClientPassword=...)
        std::string lowerKey = o.key;
        for (size_t k = 0; k < lowerKey.size(); ++k) lowerKey[k] = (char)tolower((unsigned char)lowerKey[k]);
        const bool secret = lowerKey.find("password") != std::string::npos || lowerKey.find("loginclientid") != std::string::npos;
        Log::write("Config override: [%s] %s=%s", o.section.c_str(), o.key.c_str(), secret ? "<redacted>" : o.value.c_str());
    }
    if (automated)
    {
        // An installed fullscreen or desktop-sized configuration must never
        // provoke fullscreen fallback or a desktop mode change during tests.
        bool sizeGiven = false;
        for (const CommandLine::Override &o : cl.overrides)
            if (o.section == "ClientGraphics" && (o.key == "screenWidth" || o.key == "screenHeight")) sizeGiven = true;
        config.loadString(sizeGiven ? "[ClientGraphics]\nwindowed=1\n" : "[ClientGraphics]\nwindowed=1\nscreenWidth=1280\nscreenHeight=720\n",
                          ".", "<headless-test>");
    }
    Log::write("Config: swgemu.cfg loaded, %u entries, %u missing includes", (unsigned)config.entries().size(), (unsigned)config.missingIncludes().size());
    for (size_t i = 0; i < config.missingIncludes().size(); ++i) Log::write("Config: missing include %s", config.missingIncludes()[i].c_str());
    Log::write("ClientImprovements: %s", ClientImprovements::describe(config).c_str());   // what this run asks for
    // [ClientImprovements] dpiAware (new code, not in the original) -- the process becomes per monitor DPI aware here, the earliest point where the configuration (swgemu.cfg, the
    // test switch and the command line's -s) is known, and before the first window (Os::installWindow in SetupSharedFoundation::install below; nothing before it creates
    // one: a message box of fail() ends the run).  Off: no call, the v1.0 process stays DPI unaware (on a scaled display Windows stretches its window).
    const DpiAwareness::Result dpiAwareness = DpiAwareness::apply(ClientImprovements::isOn(config, "dpiAware"));
    Log::write("DpiAwareness: %s", DpiAwareness::describe(dpiAwareness).c_str());
    // [ClientImprovements] fastCharacterSheet (new code, not in the original): the character sheet's first opening of a session is shown once the server's
    // answer has filled it instead of after the original's fixed 2 s wait (SwgCuiCharacterSheet::setShowOnAnswer).  Off: the v1.0 wait.
    SwgCuiCharacterSheet::setShowOnAnswer(ClientImprovements::isOn(config, "fastCharacterSheet"));
    // [ClientImprovements] uiScale (new code, not in the original): the size of the 2D interface in percent (UiScale.h; CuiManager::install applies it to the
    // render target).  100, the default and enabled=0: the v1.0 interface, one window pixel per interface pixel.
    UiScale::setRequestedPercent(ClientImprovements::getUiScale(config));
    if (UiScale::getRequestedPercent() != 100)
        Log::write("UiScale ([ClientImprovements] uiScale): %d %% requested", UiScale::getRequestedPercent());

    // sharedFoundation: memory block managers, CRC strings, clock, Os (FloatingPointUnit 24 bit, the application window), exit chain
    // WinMain fills the Data block with the D_game defaults, the window / class name "SwgClient", the icons and its HINSTANCE; Os::installWindow
    // then registers the class with Os::windowProc and creates the popup window.  This build has no icon resources.
    // Design decision (see X87Precision.h): the process runs at the precision the retail client runs at.  FloatingPointUnit::install (from
    // Os::install) selects the 24 bit precision control and the per-frame Os::update (FloatingPointUnit::update) re-applies it, but the foundation
    // library keeps hardware application off until the application opts in.  Every library function reads the live control word (X87::Rounder) and is bit exact
    // against the original at 24 and at 53 bits, so SWG_X87_PC53=1 only changes the precision the process runs at, not what the code models.
    const char *keepPc53 = getenv("SWG_X87_PC53");
    FloatingPointUnit::setHardwareApplyEnabled(!(keepPc53 && keepPc53[0] == '1'));
    SetupSharedFoundation::Data foundation(SetupSharedFoundation::Data::D_game);
    // The fields WinMain sets (ClientFoundationData.h): the window name, the clock that sleeps while it waits, the frame rate limit of 30 and demo mode.  Without
    // the frame rate limit the character selection runs at hundreds of frames a second and the preview creature's fade-in takes several seconds.
    // Test support: an automated run has no frame rate limit unless --frame-rate-limit asks for one.
    ClientFoundationData::fillWinMainData(foundation);
    // New code: [ClientImprovements] frameRateLimit (default the display's refresh rate, at most 144; 30 = the original) replaces WinMain's 30 for an
    // interactive run while the improvements are on; --frame-rate-limit still decides when given and an automated run still has no limit, except that a
    // frameRateLimit given in the section applies to an automated run too (HighFrameRate::chooseFrameRateLimit; the v1.0 path's choice is unchanged)
    HighFrameRate::install(config);
    const bool frameRateLimitFromSection = !cl.frameRateLimitGiven && HighFrameRate::isImprovementsEnabled() && HighFrameRate::getSettings().frameRateLimitGiven;
    foundation.frameRateLimit = HighFrameRate::chooseFrameRateLimit(HighFrameRate::getSettings(), HighFrameRate::getDisplayRefreshRate(), cl.frameRateLimitGiven,
                                                                    cl.frameRateLimitOriginal ? ClientFoundationData::kFrameRateLimit : cl.frameRateLimit, automated,
                                                                    foundation.frameRateLimit);
    foundation.hInstance = inst;
    SetupSharedFoundation::setCrashReportInformationInstall(&CrashReportInformation::install);   // the step
    SetupSharedFoundation::install(foundation, &config);
    // New code: [ClientImprovements] fastMessagePump / fastFpuControl -- Os::update's message pump and the x87 control word reads of this (the main)
    // thread; Os and FloatingPointUnit are installed now.  Off: the v1.0 pump and hardware reads.  SWG_W34_04_STATS / _ALTERNATE / _VERIFY: the measurement
    // (FrameStartImprovements.h)
    FrameStartImprovements::install(FrameStartImprovements::readSettings(config));
    Log::write("ClientImprovements: frame start: %s", FrameStartImprovements::describe().c_str());
    // the window exists; while the process is per monitor DPI aware, WM_GETDPISCALEDSIZE / WM_DPICHANGED keep its client area in physical pixels
    if (dpiAwareness.requested && DpiAwareness::isActive())
    {
        DpiAwareness::setClientSizeFunction(&dpiClientSize);
        DpiAwareness::setReportFunction(&dpiReport);
        Os::setDpiMessageHookFunction(&DpiAwareness::handleWindowMessage);
    }
    Log::write("Clock: frame rate limit %.1f frames a second%s (WinMain: %.0f, the clock sleeps while it waits)", static_cast<double>(Clock::getFrameRateLimit()),
               cl.frameRateLimitGiven ? " (--frame-rate-limit)"
                                      : (frameRateLimitFromSection ? " ([ClientImprovements] frameRateLimit)"
                                                                   : (automated ? " (automated run: none)" : (HighFrameRate::isImprovementsEnabled() ? " ([ClientImprovements])" : ""))),
               static_cast<double>(ClientFoundationData::kFrameRateLimit));
    // the original's 30 frames a second are emulated for the UI clock, the network pump, the transform timers and the camera smoothing
    // whenever the limit is not the original's; the improved limiter waits on a high resolution timer
    HighFrameRate::setEffectiveFrameRateLimit(Clock::getFrameRateLimit());
    {
        static const UIManager::UpdatePacing s_uiPacing = { &HighFrameRate::beginOriginalPacedUpdate, &HighFrameRate::endOriginalPacedUpdate };
        UIManager::SetUpdatePacing(HighFrameRate::isActive() ? &s_uiPacing : nullptr);
        const HighFrameRate::Settings &improvements = HighFrameRate::getSettings();
        Log::write("ClientImprovements: enabled=%d; high frame rate: frameRateLimit %s (display refresh %d Hz) -> limit %.1f, the original's 30 frames a second pacing "
                   "%s; framePacing=%d (high resolution waitable timer %s)",
                   improvements.improvementsEnabled ? 1 : 0, improvements.frameRateLimitGiven ? "given" : "the display's refresh rate (at most 144)", HighFrameRate::getDisplayRefreshRate(),
                   static_cast<double>(Clock::getFrameRateLimit()),
                   HighFrameRate::isActive() ? "emulated for the UI clock, the network pump, the object and game schedulers, the transform timers and the chase camera"
                                             : "not needed (the v1.0 path)",
                   HighFrameRate::isFramePacingActive() ? 1 : 0,
                   // only asked when the improved limiter is on: the question creates the timer, which the key-off path never does
                   !HighFrameRate::isFramePacingActive() ? "not used" : (Clock::isHighResolutionTimerAvailable() ? "available" : "not available: the original's wait"));
    }
    // SetupSharedFoundation installs the ConfigFile, and DebugFlags::config reads every registered flag from it from then on (ConfigFile::isInstalled).
    // DebugFlags is given the configuration here; without it a key such as [ClientGame/SpaceTargetBracketOverlay] disable=false does nothing.
    DebugFlags::setConfigFile(&config);
    // Report::install is a step of SetupSharedFoundation::install in the original; the foundation library here does not link sharedDebug, so
    // it runs here.  SetupSharedLog::install (later in WinMain) binds the Report callbacks to the LogManager when [SharedLog] asks for it; until
    // then (and otherwise) the log callback goes to this program's log.
    Report::install();
    Report::bindLogCallback(&reportToLog);
    // WinMain starts with SetupSharedThread::install (the thread data the exit chain needs; this program does not call it) and SetupSharedDebug::install
    // (Profiler, ProfilerTimer, PerformanceTimer, CallStackCollector).  Their exit chain entries need the PerThreadData that SetupSharedFoundation installs in this
    // build, so SetupSharedDebug runs right after it.
    SetupSharedDebug::install();

    // ---- file system ----
    TreeFile vfs;
    vfs.setLooseRoot(currentDirectory());   // loose files under the client directory are probed first (as tests/assets/InstallVfs.h)
    int mounted = 0;
    std::vector<std::string> missing;
    mountSearchTrees(config, vfs, mounted, missing, profile.ok ? installDirectory : std::string());
    Log::write("FileSystem: mounted %d TRE archives (%u configured but unavailable)", mounted, (unsigned)missing.size());
    for (size_t i = 0; i < missing.size(); ++i) Log::write("FileSystem: not mounted: %s", missing[i].c_str());
    if (mounted == 0) return fail(4, automated, "no TRE archives could be mounted from [SharedFile] searchTree_* entries");

    std::vector<uint8_t> probe;
    if (!vfs.open(kProbeAsset, probe) || probe.empty())
        return fail(4, automated, std::string("probe asset not readable through the VFS: ") + kProbeAsset);
    TreeFile::Resolved res;
    vfs.resolve(kProbeAsset, res);
    Log::write("FileSystem: read %s = %u bytes (from %s, priority %d)", kProbeAsset, (unsigned)probe.size(),
               res.archive ? res.archive->path().c_str() : "<loose>", res.priority);

    // sharedMath (WinMain right before SetupSharedUtility): ConfigSharedMath, PaletteArgb, PaletteArgbList, CompressedQuaternion (the precision tables of the
    // compressed keyframe rotations), Transform (SSE / FPU multiply) ----
    SetupSharedMath::install(config);

    // sharedUtility: ConfigSharedUtility, option managers (swgemu_machineoptions.iff), DataTableManager, ...
    IffSource::setTreeFile(&vfs);
    // the [SharedFile] keys (ConfigSharedFile::install, SetupSharedFile in WinMain) and the asynchronous loader's file calls go to this
    // TreeFile; the CachedFileManager's cache list (CachedFileManager::install below) fills its search cache while a scene loads
    AsynchronousLoaderTreeFile::install(&vfs, &config);
    s_cacheTreeFile = &vfs;
    CachedFileManager::setCacheFileFunction(&cacheFileInTreeFile);
    SetupClientGame::installFileAccess(vfs);   // the object template / appearance template file access (before SetupSharedObject: the crc string table is read there)
    // the terrain generator's images (colour ramps, bitmap families) come from this TreeFile, as the original's TerrainGenerator::load reads them through the global
    // one (Image::load).  Without it every ramp affector leaves the colour maps white (the HUD radar, which draws them, is a flat white disc) and the bitmap filters
    // mask nothing.
    ProceduralTerrainAppearanceTemplate::setImageFileReader([&vfs](const std::string &name, std::vector<uint8_t> &bytes) { return vfs.open(name, bytes); });
    struct TerrainImageReaderBinding
    {
        ~TerrainImageReaderBinding() { ProceduralTerrainAppearanceTemplate::setImageFileReader(swg::terrain::TerrainFileReader()); }   // never outlives vfs
    } terrainImageReaderBinding;
    (void)terrainImageReaderBinding;
    // in order: ConfigSharedUtility, CurrentUser/LocalMachine option managers, DataTableManager::install(true)
    // WorldSnapshotReaderWriter::Node, Callback, CachedFileManager(allowFileCaching = 1: WinMain sets Data byte 0), then PooledString and
    // LocationManager (installed right below).
    SetupSharedUtilityServices::install(config, true, &installDataTableManager);
    PooledString::install();
    LocationManager::install();
    // which machine options the option manager read (LocalMachineOptionManager::install opens swgemu_machineoptions.iff of the working directory)
    Log::write("LocalMachineOptionManager: %s %s in %s", ProfileRoot::kMachineOptionsFileName,
               IffSource::exists(ProfileRoot::kMachineOptionsFileName) ? "read" : "not found (every machine option keeps its default)", currentDirectory().c_str());

    // sharedRandom (with the seed time(NULL), WinMain right after SetupSharedUtility)
    // test harness only, no original counterpart: SWG_REPLAY_FIXED_STEP=1 seeds it with a constant, so the particle emitters draw the same numbers in every process;
    // unset, the seed is the original's time(NULL)
    SetupSharedRandom::install(config, WalkReplay::fixedStepRequested() ? 20261115 : static_cast<int32_t>(time(nullptr)));

    // sharedLog (procId "SwgClient", flushOnWrite true; WinMain right after sharedRandom; sharedLog's file class is sharedFile's AbstractFile):
    // ConfigSharedLog / LogManager / FileLogObserver / NetLogObserver, and the Report log / warning / fatal callbacks when the [SharedLog] keys ask for them (the callback above
    // stays the default otherwise).
    SetupSharedLog::install(&config, std::string("SwgClient"), true);

    // sharedObject: WinMain fills the Data with useSlotIdManager(hardpoints), useCustomizationIdManager and timed appearance templates
    {
        SetupSharedObjectCore::Data objectData;
        objectData.slot.setUseSlotIdManager(true);
        objectData.slot.setUseCustomizationIdManager();
        objectData.useTimedTemplates = true;                       // Data +0x14
        objectData.ensureDefaultAppearanceExists = true;           // Data +0x15: the original Data constructor sets it; AppearanceTemplateList::install then Fatals unless appearance/defaultappearance.apt exists
        // Data +0x1c: the original Data constructor leaves objectsAlterChildrenAndContents true and WinMain does not change it, so Object::alter
        // alters the children and Container::alter the contained items; the contained objects' ClientObject::alter is what runs handleContainerChange,
        // i.e. CreatureObject::addedToContainer -> SkeletalAppearance2::wear.  (SetupSharedObjectCore::Data defaults it to false, which the older tests rely on.)
        objectData.objectsAlterChildrenAndContents = true;
        objectData.installCustomizationData = &installCustomizationData;    // the CustomizationData steps, at their place in the install
        objectData.installTrackingDynamics = &TrackingDynamics::install;
        SetupSharedObjectCore::install(objectData, config);
        ObjectExternals::installSharedObjectHooks();               // binds the Object seams (world cell, containers, network ids, alter scheduler) to the classes that exist
        Log::write("SharedObject: installed (Object, CellProperty world cell, AlterScheduler, appearance templates, CustomizationData, TrackingDynamics pool)");
    }

    // sharedGame (SetupSharedGame::Data with the game scheduler and the mount valid scale range table on) and sharedTerrain
    {
        SetupSharedGame::Data gameData;
        gameData.setUseGameScheduler(true);
        gameData.setUseMountValidScaleRangeTable(true);
        gameData.setLocalizationTreeFile(&vfs);                    // LocalizationManager::install opens the .stf string tables through the TreeFile
        WorldObjectBindings::bindSharedGameCustomization(gameData);   // CustomizationManager, SharedImageDesignerManager and AssetCustomizationManager at their place
        SetupSharedGame::install(gameData, config);
        SetupSharedTerrain::install(config);
        Log::write("SharedGame / SharedTerrain: installed (see the UNIMPLEMENTED lines for the parts of the install lists that are not reconstructed)");
    }

    // WinMain after SetupSharedTerrain: SetupSharedXml, SetupSharedPathfinding
    // SetupSharedXml::install: libxml2 is not part of this build, so the install runs without a backend and XmlTreeDocumentList::fetch reports the missing
    // parser (UNIMPLEMENTED) when a document is first requested.
    SetupSharedXml::install(nullptr);
    SetupSharedPathfinding::install(config);

    // clientAudio (WinMain right before SetupClientGraphics): the sound templates and the Miles system (MSS32.DLL of the client directory; a failing
    // Miles start leaves audio disabled).  The library reaches the TreeFile and the options through its AudioServices seams ----
    TreeFileAudioFileSystem audioFiles(&vfs);
    SoundTemplate::setMemoryLimit(MemoryManager::getLimit());     // SoundTemplate::addSample's limit gate reads
    AudioServices::setFileSystem(&audioFiles);
    AudioOptions::setConfigFile(&config);
    // The original links MSS32.DLL by import (the loader binds it before WinMain); this client binds it here, before Audio::install reads
    // [ClientAudio] disableMiles.  A missing DLL / export leaves the Miles table empty: Audio::install then reports it and disables audio (a client without sound).
    // AudioBackEnd::bind makes that binding ([ClientAudio] audioBackEnd: miles -- the x86 default, through Miles::loadLibrary -- or the Miles
    // replacement of src/client/audio/backend, the only back end on x64); nothing is bound when disableMiles is set.
    {
        char exePath[MAX_PATH] = {};
        std::string milesPath = "Mss32.dll";
        if (GetModuleFileNameA(nullptr, exePath, MAX_PATH) != 0)
        {
            std::string dir(exePath);
            const std::string::size_type slash = dir.find_last_of("\\/");
            if (slash != std::string::npos)
            {
                const std::string candidate = dir.substr(0, slash + 1) + "Mss32.dll";
                if (GetFileAttributesA(candidate.c_str()) != INVALID_FILE_ATTRIBUTES)
                    milesPath = candidate;
            }
        }
        std::string audioLog;
        AudioBackEnd::bind(config, milesPath, &audioLog);
        if (!audioLog.empty() && !config.getKeyBool("ClientAudio", "disableMiles", 0, false))
            Log::write("%s", audioLog.c_str());
    }
    SetupClientAudio::install();
    Log::write("ClientAudio: installed (Audio::isEnabled %d; [ClientAudio] disableMiles decides whether Miles starts)", Audio::isEnabled() ? 1 : 0);

    // ---- window + graphics ----
    // SetupClientGraphics defaults: 1024 x 768, not windowed, rasterMajor 5; swgemu.cfg overrides them.
    const int width = config.getKeyInt("ClientGraphics", "screenWidth", 0, 1024);
    const int height = config.getKeyInt("ClientGraphics", "screenHeight", 0, 768);
    const bool windowed = config.getKeyBool("ClientGraphics", "windowed", 0, false);
    const int rasterMajor = config.getKeyInt("ClientGraphics", "rasterMajor", 0, 5);
    Log::write("Config: [ClientGraphics] %dx%d windowed=%d rasterMajor=%d", width, height, windowed ? 1 : 0, rasterMajor);

    // The window already exists (Os::installWindow above); the Direct3d9 plugin sizes, styles and shows it (windowed / full screen).
    HWND hwnd = static_cast<HWND>(Os::getWindowHandle());
    if (!hwnd) return fail(5, automated, "the application window was not created by Os");
    Log::write("Window: created by Os::installWindow (graphics sizes it to %dx%d)", width, height);

    const bool worldReplay = !cl.worldReplay.empty();
    const bool spaceFlight = !cl.spaceFlight.empty();                  // the offline space flight (SpaceFlightReplay.h)
    const bool worldMode = worldReplay || spaceFlight;
    if (cl.smoke || worldMode)
        config.loadString("[Direct3d9]\n\tscreenShotBackBuffer=1\n", ".", "<smoke>");   // lockable back buffer: the smoke draw / the screenshots read its pixels back
    if (worldMode)
    {
        // a world window of a fixed size unless the command line gave one (the screenshots are written at the window size)
        bool sizeGiven = false;
        for (size_t i = 0; i < cl.overrides.size(); ++i)
            if (cl.overrides[i].section == "ClientGraphics" && (cl.overrides[i].key == "screenWidth" || cl.overrides[i].key == "screenHeight"))
                sizeGiven = true;
        if (!sizeGiven)
            config.loadString("[ClientGraphics]\n\tscreenWidth=1280\n\tscreenHeight=720\n\twindowed=1\n", ".", "<world-replay>");
    }
    DllExportServices::setConfig(&config);                    // ConfigFile::getKeyBool/getKeyInt services the plugin imports
    ClientGraphicsSetup::installHost(hwnd, vfs);
    Log::write("Graphics: loading plugin recon_s2%02d_r.dll from %s (rasterMajor=%d)", rasterMajor, exeDir.c_str(), rasterMajor);
    int exitCode = 0;
    unsigned long framesPresented = 0;
    const bool graphicsUp = ClientGraphicsSetup::install(config);
    if (!graphicsUp)
    {
        const StringId &e = Graphics::getLastError();
        exitCode = fail(6, automated, "graphics: Graphics::install failed" + (e.isInvalid() ? std::string() : (": " + e.getTable() + ": " + e.getText())));
    }
    else
    {
        unsigned impl = 0, unimpl = GL_API_SLOT_COUNT;
        char name[32];
        _snprintf(name, sizeof(name) - 1, "recon_s2%02d_r.dll", rasterMajor);
        name[sizeof(name) - 1] = 0;
        if (HMODULE plugin = GetModuleHandleA(name))
            if (ReconGetSlotStatsFunction stats = (ReconGetSlotStatsFunction)GetProcAddress(plugin, "Recon_GetSlotStats")) stats(&impl, &unimpl);
        const int shaderCapability = Graphics::getShaderCapability();
        Log::write("Graphics: device created: %dx%d windowed=%d, shader capability %d.%d, %d MB video memory, shaders %s, Gl_api slots: %u implemented / %u UNIMPLEMENTED of %d",
                   Graphics::getFrameBufferMaxWidth(), Graphics::getFrameBufferMaxHeight(), Graphics::isWindowed() ? 1 : 0,
                   (shaderCapability >> 8) & 0xff, shaderCapability & 0xff, Graphics::getVideoMemoryInMegabytes(),
                   Graphics::requiresVertexAndPixelShaders() ? "required" : "optional", impl, unimpl, GL_API_SLOT_COUNT);
        // how many screen pixels the window covers (queries only, with dpiAware on or off)
        Log::write("Display: %s", DpiAwareness::describeWindow(hwnd, Graphics::getFrameBufferMaxWidth(), Graphics::getFrameBufferMaxHeight()).c_str());
    }

    // the Direct3D plugin and the libraries behind it are loaded now: keep the crash filter and trace theirs too
    CrashCapture::reassertFilter();
    CrashCapture::hookProcessExit();

    // input and the game scene (WinMain after SetupClientGraphics::install)
    GameScene scene;
    bool sceneUp = false;
    if (graphicsUp && exitCode == 0)
    {
        IoWinManager::install();                                             // the event queue, the Os character / cursor hooks
        if (!cl.noInput && !worldMode)
        {
            // SetupClientDirectInput::install(hInstance, Os::getWindowHandle, 0x1d, Graphics::isWindowed) and the hooks ..
            DirectInput::setFileReader([&vfs](const char *path, std::vector<uint8_t> &out) { return vfs.open(path, out); });   // datatables/scancode_map/scancode_map.iff
            SetupClientDirectInput::install(config, inst, hwnd, 0x1d, &Graphics::isWindowed);
            DirectInput::setScreenShotFunction(&screenShotHook);
            DirectInput::setToggleWindowedModeFunction(&toggleWindowedModeHook);
            DirectInput::setRequestDebugMenuFunction(&requestDebugMenuHook);
            Os::setDeactivateHookFunction(&DirectInput::unacquireAllDevices);
            Log::write("Input: DirectInput installed (mouse %s, %d joysticks)", DirectInput::isMouseAvailable() ? "available" : "missing",
                       DirectInput::getNumberOfJoysticksAvailable());
        }
        // SetupClientObject (WinMain: Data, then right after the DirectInput hooks): the ClientObject
        // configuration, the static-world appearance templates (DTLA / CMPA / MESH) registered with AppearanceTemplateList and the special
        // appearances, TimerObject / HardpointObject and the shadow system of src/client/objectSpecial at their places; the SPI_GETMOUSE read is the hook below; GameCamera::install through Data::installGameCamera.
        {
            // the limit gates of the object library (ShadowVolume::install below 375 MB, DetailAppearanceTemplate below 281 MB) read MemoryManager::getLimit
            ClientObjectHost objectHost = ClientObjectHost::get();
            objectHost.memoryManagerGetLimit = &MemoryManager::getLimit;
            ClientObjectHost::set(objectHost);
        }
        SetupClientObject::Data clientObjectData;
        clientObjectData.applyMouseAcceleration = &MouseCursor::setAccelerationFromSystem;   // the SPI_GETMOUSE read
        // GameCamera::install runs inside SetupClientObject::install, after ShadowVolume::install, as in the original; the screen shader name it
        // fetches is the [ClientObject] screenShader option (read by the first step of that install)
        CameraExternals::hooks().getScreenShaderName = &ClientObjectConfig::getScreenShader;
        clientObjectData.installGameCamera = &GameCamera::install;
        SetupClientObject::install(clientObjectData, config);
        Log::write("ClientObject: installed (DetailAppearance(Template), ComponentAppearanceTemplate, MeshAppearance(Template), Timer / Hardpoint objects, "
                   "Sprite / Beam / Marker / Trail / Ribbon appearances, ShadowManager / ShadowVolume / ShadowBlobManager)");

        // WinMain after SetupClientObject: SetupClientAnimation, SetupClientSkeletalAnimation (Data:
        // allowLod0Skipping, stitched skin not inherited), SetupClientTextureRenderer, SetupClientTerrain (SetupClientGame runs the
        // terrain statics, world modes), SetupClientParticle
        SetupClientAnimation::install(&config, &vfs);                       // the playback script framework; .pst files through the TreeFile
        {
            SetupClientSkeletalAnimationFull::Data skeletalData;
            skeletalData.config = &config;
            skeletalData.memoryClass = MemoryManager::getLimit();           // the limit WinMain set; 2047 is only the image's value
            SetupClientSkeletalAnimationFull::install(skeletalData);
            Log::write("ClientSkeletalAnimation: SoftwareBlendSkeletalShaderPrimitive multi-stream vertex buffers %d, SSE skinning %d",
                       SoftwareBlendSkeletalShaderPrimitive::getUseMultiStreamVertexBuffers() ? 1 : 0, SoftwareBlendSkeletalShaderPrimitive::getUseSse() ? 1 : 0);
        }
        bindBlueprintTextureRenderer();                                     // the two hooks SetupClientTextureRenderer::install calls
        ConfigClientTextureRenderer::setConfigSource(&config);              // the ConfigFile that ConfigClientTextureRenderer reads
        SetupClientTextureRenderer::install();
        Log::write("ClientTextureRenderer: installed (texture baking %s)", ConfigClientTextureRenderer::getDisableTextureBaking() ? "disabled" : "enabled");
        // the skeletal mesh templates and reach TextureRendererList / TextureRendererShaderPrimitive (the original calls them
        // directly; this client binds the mesh package's MeshAssetServices once both sides are installed)
        SoftwareBlendSkeletalShaderPrimitive::bindTextureRenderers();
        SetupClientParticle::install(&config);
        Log::write("ClientAnimation / ClientSkeletalAnimation / ClientParticle: installed (playback scripts, skeletal appearances with the CPU skinned primitives "
                   "and their texture renderers, particle effects)");
        InputMap::setFileReader([&vfs](const char *path, std::vector<uint8_t> &out) { return vfs.open(path, out); });   // input/groundinputmap_*.iff (Iff::open -> TreeFile)
        // CuiKeymap::install (a CuiManagerManager step) reads input/inputnames.iff through the TreeFile (Iff::open in the original)
        CuiKeymap::setFileReader([&vfs](const char *path, std::vector<uint8_t> &out) { return vfs.open(path, out); });
        ConfigClientGame::install(config);                                   // camera / scene keys
        // WinMain (after the single-instance semaphore): the game feature bits are [Station] gameFeatures without [ClientGame] gameBitsToClear
        // plus 0x10 (Jump to Lightspeed retail) when setJtlRetailIfBetaIsSet and a beta bit (0xc) is present; the subscription bits are [Station]
        // subscriptionFeatures.  The species list of character creation, the splash and the radial menu read them.
        {
            uint32_t featureBits = static_cast<uint32_t>(config.getKeyInt("Station", "gameFeatures", 0, 0)) &
                                   ~static_cast<uint32_t>(config.getKeyInt("ClientGame", "gameBitsToClear", 0, 0));
            if (config.getKeyBool("ClientGame", "setJtlRetailIfBetaIsSet", 0, false) && (featureBits & 0xcu) != 0)
                featureBits |= 0x10u;
            Game::setGameFeatureBits(featureBits);
            Game::setSubscriptionFeatureBits(static_cast<uint32_t>(config.getKeyInt("Station", "subscriptionFeatures", 0, 0)));
            Log::write("ClientMain: game feature bits 0x%x, subscription feature bits 0x%x", featureBits, Game::getSubscriptionFeatureBits());
        }
        // TangibleObject's callback manager seams on the CuiPreferences callback have one production owner
        // ChatPrefsHooks (ClientScreenHosts::installAll in CuiRuntime::install)
        if (cl.cui)
        {
            // the CUI replaces the debug scene; SetupClientGame installs the object / world systems the character-select -> world path needs
            SetupClientGame::Data gameData;
            gameData.systemMemoryMegabytes = MemoryManager::getLimit();
            SetupClientGame::install(gameData, config);
            CuiRuntime::Options cuiOptions;
            cuiOptions.files = &vfs;
            cuiOptions.config = &config;
            cuiOptions.startWithSplash = !cl.cuiNoSplash && !cl.cuiSelfTestServer;
            cuiOptions.selfTestServer = cl.cuiSelfTestServer;
            if (!CuiRuntime::install(cuiOptions))
                exitCode = fail(7, automated, "CUI: CuiManager could not be installed (see the log)");
        }
        else if (!worldMode)
        {
            sceneUp = scene.install(Graphics::getFrameBufferMaxWidth(), Graphics::getFrameBufferMaxHeight());
            if (!sceneUp)
                exitCode = fail(7, automated, "game scene: the camera / ground input map could not be set up");
        }
        else
        {
            // SetupClientGame::install (the subset): RenderWorld, the object / terrain systems and the seams bound to the sharedObject classes
            SetupClientGame::Data gameData;
            gameData.systemMemoryMegabytes = MemoryManager::getLimit();
            SetupClientGame::install(gameData, config);
        }
    }

    // ---- smoke draw: one real textured primitive through the whole render pipeline (see SmokeDraw.h) ----
    bool smokeDraw = false;
    bool smokeVerified = false;
    if (graphicsUp && exitCode == 0 && cl.smoke)
    {
        smokeDraw = SmokeDraw::prepare(vfs);
        if (!smokeDraw)
            exitCode = fail(7, automated, "smoke draw: the shader / texture of the test primitive could not be prepared");
    }

    // ---- world replay: the Game loop draws the GroundScene built from a captured stream (see WorldReplay.h) ----
    if (graphicsUp && exitCode == 0 && worldReplay)
    {
        WorldReplayOptions options;
        options.config = &config;
        options.capturePath = cl.worldReplay;
        options.screenshotPath = cl.screenshot;
        options.eyeHeight = cl.eyeHeight;
        options.maxFrames = cl.worldFrames;
        options.forcedTimeOfDay = cl.timeOfDay;
        options.holdSeconds = cl.holdSeconds;
        options.walk = cl.walk;
        // the terrain chunks come from the original's worker thread (ClientProceduralTerrainAppearanceTemplate::createAppearance).  The
        // walk replay runs on a fixed frame time so that every run takes the same steps (WalkReplay.h): its chunks are built in the frame, at most 8 per alter (the
        // inline pump, not the original).  SWG_TERRAIN_INLINE_PUMP=1 asks the same of any world replay (a test that needs the chunks at fixed frames).
        {
            const char *const inlinePump = getenv("SWG_TERRAIN_INLINE_PUMP");
            if (cl.walk || (inlinePump && inlinePump[0] == '1') || WalkReplay::fixedStepRequested())   // SWG_REPLAY_FIXED_STEP=1 too
            {
                ClientProceduralTerrainAppearance::setCreateAppearanceOptions(ClientProceduralTerrainAppearance::Options());
                Log::write("WorldReplay: the terrain chunks are built in the frame (at most %d per alter: the inline pump of the %s, not the original's worker thread)",
                           ClientProceduralTerrainAppearance::Options().maximumChunksPerPump, cl.walk ? "walk replay's fixed frames" : "SWG_TERRAIN_INLINE_PUMP / SWG_REPLAY_FIXED_STEP run");
            }
        }
        options.shadowAb = cl.shadowAb;
        options.particleAb = cl.particleAb;
        options.bloomAb = cl.bloomAb;
        if (cl.cui)
        {
            // the CUI (CuiManager with the HUD) runs inside the replayed Game loop: the replay is the scene, the HUD is built by the scene change message
            options.afterGameInstall = &CuiRuntime::prepareWorldReplay;
            options.uiUpdate = &CuiRuntime::uiUpdate;
            // what the live ground HUD looks like when the shots are taken (the headless check reads it): <screenshot>.hud.txt
            s_hudReportPath = withoutPngExtension(cl.screenshot);
            s_hudReportPath += ".hud.txt";
            options.beforeTeardown = &writeHudReport;
            options.afterSceneChange = &FlowProbe::run;         // only used by SWG_TEST_SCENE_CHANGE runs (WorldReplay.cpp runSceneChangeProbe)
            if (cl.inputScript)
            {
                std::string scriptReport = s_hudReportPath;
                const size_t dot = scriptReport.rfind(".hud.txt");
                if (dot != std::string::npos)
                    scriptReport.resize(dot);
                CuiInputScript::setReportPath(scriptReport + ".input.txt");
                options.scriptedInput = &CuiInputScript::frame;
            }
            else if (cl.targetScript)
            {
                std::string scriptReport = s_hudReportPath;
                const size_t dot = scriptReport.rfind(".hud.txt");
                if (dot != std::string::npos)
                    scriptReport.resize(dot);
                CuiTargetScript::setReportPath(scriptReport + ".target.txt");
                options.scriptedInput = &CuiTargetScript::frame;
            }
        }
        options.hasCamera = cl.hasCamera;
        options.cameraX = cl.cameraX;
        options.cameraZ = cl.cameraZ;
        options.cameraYawDegrees = cl.cameraYawDegrees;
        WorldReplayReport report;
        const bool ok = runWorldReplay(options, vfs, report);
        std::string reportPath = withoutPngExtension(cl.screenshot);
        reportPath += ".report.txt";
        writeWorldReplayReport(reportPath, options, report);
        Log::write("World replay: %s%s%s (report %s)", ok ? "OK" : "FAILED", ok ? "" : ": ", report.failure.c_str(), reportPath.c_str());
        if (!ok)
            exitCode = 7;
        if (cl.cui)
            CuiRuntime::shutdown();                 // CuiManager::remove and the managers' listeners, before the static destructors run
    }

    // ---- the offline space flight (see SpaceFlightReplay.h) ----
    if (graphicsUp && exitCode == 0 && spaceFlight)
    {
        SpaceFlightOptions options;
        options.config = &config;
        options.zone = cl.spaceFlight;
        options.screenshotPath = cl.screenshot;
        options.maxFrames = cl.worldFrames;
        options.hyperspace = !cl.noHyperspace;
        options.targetShip = cl.spaceTarget;                            // --space-target
        options.groupScene = cl.spaceGroup;                             // --space-group
        if (cl.cui)
        {
            options.describeUi = &CuiRuntime::describeSpaceUi;          // the UI probes of the report
            options.performUiAction = &CuiRuntime::performUiAction;
            // the loading screens run: the CUI runs inside the flight's Game loop (as with --world-replay), the planets come first and every loading page is watched
            options.afterGameInstall = &CuiRuntime::prepareWorldReplay;
            options.uiUpdate = &CuiRuntime::uiUpdate;
            options.describeLoadingPage = &CuiRuntime::describeLoadingPage;
            options.loadingScreens = true;
        }
        SpaceFlightReport report;
        const bool ok = runSpaceFlight(options, vfs, report);
        std::string reportPath = withoutPngExtension(cl.screenshot);
        reportPath += ".report.txt";
        writeSpaceFlightReport(reportPath, options, report);
        Log::write("Space flight: %s%s%s (report %s)", ok ? "OK" : "FAILED", ok ? "" : ": ", report.failure.c_str(), reportPath.c_str());
        if (!ok)
            exitCode = 7;
        if (cl.cui)
            CuiRuntime::shutdown();
    }

    // ---- main loop ----
    // Per frame, in the order of the retail Game loop: Os::update (FloatingPointUnit::update, the message pump, Clock::update) -> DirectInput::update (device
    // state -> IoWinManager queue) -> IoWinManager::processEvents (the GameScene feeds the input map) -> camera alter -> Graphics update / scene / present.
    // The smoke run additionally scripts a key press (the Up arrow of the ground input map = message 0x7c "move forward" of the FreeCamera) and checks that the
    // camera moved forward and sideways not at all, which exercises Os -> IoWinManager -> InputMap -> MessageQueue -> FreeCamera in the real executable.
    Vector smokeStart;

    if (graphicsUp && exitCode == 0 && cl.cui && !worldMode)
    {
        CuiRuntime::RunOptions runOptions;
        runOptions.smoke = cl.smoke;
        runOptions.smokeFrames = cl.smokeFrames;
        runOptions.noInput = cl.noInput;
        runOptions.selfTest = cl.cuiSelfTest;
        runOptions.selfTestServer = cl.cuiSelfTestServer;
        runOptions.config = &config;
        exitCode = CuiRuntime::run(runOptions);
        CuiRuntime::shutdown();
    }
    else if (graphicsUp && exitCode == 0 && !worldMode)
    {
        Log::write("Main loop: start%s", cl.smoke ? " (smoke)" : "");
        while (Os::update() && !Os::wasQuitRequested())
        {
            // ours: s207_r.dll (and libraries loaded later) replace the unhandled exception filter; without this call a crash after the login leaves no report
            CrashCapture::reassertFilter();
            if (!cl.noInput)
                DirectInput::update();
            const float dt = Clock::frameTime();
            IoWinManager::processEvents(dt);
            if (scene.isQuitRequested() && !cl.smoke)
                break;
            if (cl.smoke)
            {
                if (framesPresented == 3)
                {
                    smokeStart = scene.getCameraPosition();
                    IoWinManager::queueKeyDown(0, 200);                      // DIK_UP, bound to CMD_walk (level message 0x7c) in groundinputmap_swg.iff
                }
                if (framesPresented == 3 + 12)
                    IoWinManager::queueKeyUp(0, 200);
            }
            scene.update(dt);

            // SCAFFOLDING: the clear colour cycles with the frame number while the smoke draw is up (the scene draws over it afterwards)
            const float t = (float)framesPresented * 0.02f;
            const float r = 0.10f + 0.08f * (0.5f + 0.5f * sinf(t));
            const float g = 0.12f + 0.08f * (0.5f + 0.5f * sinf(t + 2.1f));
            const float b = 0.25f + 0.10f * (0.5f + 0.5f * sinf(t + 4.2f));
            const uint32_t argb = 0xFF000000u | ((uint32_t)(r * 255.0f) << 16) | ((uint32_t)(g * 255.0f) << 8) | (uint32_t)(b * 255.0f);
            Graphics::update(dt);
            Graphics::beginScene();
            Graphics::clearViewport(true, argb, true, 1.0f, true, 0);
            if (smokeDraw)
                SmokeDraw::drawFrame();
            // the pixel read-back of the smoke draw looks at fixed pixels of the third frame: the debug scene starts after it
            if (!cl.smoke || framesPresented > 2)
                scene.render();
            Graphics::endScene();
            if (cl.smoke && sceneUp && (framesPresented == 5 || framesPresented + 1 == (unsigned long)cl.smokeFrames))
            {
                // optional evidence for the scene: SWG_SMOKE_SHOTS=<existing directory> writes smoke_<frame>.tga / .bmp / .jpg of the back buffer before the present
                // (all three writers of the plugin's screenShot, from the same pixels)
                char shotDirectory[MAX_PATH];
                if (GetEnvironmentVariableA("SWG_SMOKE_SHOTS", shotDirectory, MAX_PATH) > 0)
                {
                    char shotName[MAX_PATH + 32];
                    _snprintf(shotName, sizeof(shotName) - 1, "%s/smoke_%03lu", shotDirectory, framesPresented);
                    shotName[sizeof(shotName) - 1] = 0;
                    const GlScreenShotFormat savedFormat = Graphics::getScreenShotFormat();
                    static const char *const formatNames[3] = { "tga", "bmp", "jpg" };
                    for (int format = 0; format < 3; ++format)
                    {
                        Graphics::setScreenShotFormat(static_cast<GlScreenShotFormat>(format));
                        Log::write("Smoke shot: %s.%s (%s)", shotName, formatNames[format], Graphics::screenShot(shotName) ? "written" : "failed");
                    }
                    Graphics::setScreenShotFormat(savedFormat);
                }
            }
            if (smokeDraw && framesPresented == 2)      // the third frame: read the back buffer before it is presented
            {
                // the scratch screenshot is this run's own file: in the profile root, else in the temp directory under the process id (two smoke runs that start together would
                // otherwise write, read and delete the same file of the temp directory)
                std::string scratch;
                if (!ProfileRoot::activeRoot().empty())
                    scratch = ProfileRoot::activeRoot() + "\\swgclient_smoke_shot";
                else
                {
                    char tempDirectory[MAX_PATH];
                    GetTempPathA(MAX_PATH, tempDirectory);
                    scratch = std::string(tempDirectory) + "swgclient_smoke_shot_" + std::to_string(static_cast<unsigned long>(GetCurrentProcessId()));
                }
                if (!SmokeDraw::verify(scratch, argb))
                {
                    exitCode = 7;
                    Log::write("Main loop: smoke draw verification failed");
                    break;
                }
                smokeVerified = true;
            }
            if (Graphics::present()) ++framesPresented;   // false = device lost/reset: the plugin already handled it, skip the frame
            if (cl.smoke && (int)framesPresented >= cl.smokeFrames)
            {
                Log::write("Main loop: smoke frame budget reached");
                break;
            }
        }
        Log::write("Main loop: end after %lu frames presented (quit requested by the window: %d)", framesPresented, Os::wasQuitRequested() ? 1 : 0);
        if (smokeDraw && !smokeVerified && exitCode == 0)        // the loop ended before the read-back frame: the draw was never checked
            exitCode = fail(7, automated, "smoke draw: the main loop ended before the back buffer was read back (needs --smoke 3 or more frames)");
        if (cl.smoke && exitCode == 0 && sceneUp && cl.smokeFrames >= 3 + 12 + 2)
        {
            const Vector end = scene.getCameraPosition();
            const bool forward = end.z > smokeStart.z + 0.001f && std::fabs(end.x - smokeStart.x) < 0.001f && std::fabs(end.y - smokeStart.y) < 0.001f;
            Log::write("Smoke input: camera moved from (%.4f, %.4f, %.4f) to (%.4f, %.4f, %.4f): %s", smokeStart.x, smokeStart.y, smokeStart.z, end.x, end.y, end.z,
                       forward ? "forward as scripted" : "WRONG");
            if (!forward)
                exitCode = fail(7, automated, "smoke input: the scripted key press did not move the free camera forward");
        }
    }

    // SWG_W34_04_VERIFY=1 only: what the self-checks of the fast message pump and the x87 shadow found over the run
    {
        const std::string frameStartVerify = FrameStartImprovements::verifySummary();
        if (!frameStartVerify.empty())
            Log::write("verify: %s", frameStartVerify.c_str());
    }

    // ---- ordered teardown: scene -> input -> exit chain (graphics, textures, option managers, ...) -> file system -> config ----
    RuntimeProbe::checkpoint("shutdown");
    RuntimeProbe::beginProfile("shutdown (scene, exit chain, file system, config)");                         // SWG_PERF_PROFILE
    const DWORD shutdownStart = GetTickCount();
    scene.shutdown();
    if (smokeDraw)
        SmokeDraw::shutdown();
    Log::write("Shutdown: exit chain (SetupSharedFoundation::remove)");
    DebugHeapCheck::beginTeardown("exit chain");                       // SWG_DEBUG_HEAP_CHECK only
    SetupSharedFoundation::remove();
    DebugHeapCheck::endTeardown("exit chain");
    Log::write("Shutdown: window (owned by Os, destroyed with the process)");
    Log::write("Shutdown: file system (%d archives)", mounted);
    vfs = TreeFile();
    Log::write("Shutdown: config");
    config = ConfigFile();
    RuntimeProbe::endProfile();
    Log::write("Shutdown: took %lu ms", static_cast<unsigned long>(GetTickCount() - shutdownStart));
    DebugHeapCheck::finish();                                           // the last heap check and the summary line
    Log::write("Shutdown complete, exit code %d", exitCode);
    Log::remove();
    return exitCode;
}

// Every way out of WinMain is logged (the log file is appended to directly, so this also works after Log::remove)
int WINAPI WinMain(HINSTANCE inst, HINSTANCE, LPSTR, int)
{
    // the function the entry point calls: the MemoryManager limit from SWGCLIENT_MEMORY_SIZE_MB, else from the physical memory, then
    // the WinMain body (clientMain)
    ClientMemoryLimit::install();
    const int code = clientMain(inst);
    CrashCapture::noteExit("WinMain returns", code);
    ProfileRoot::finishRun(code);          // an automatic profile root is removed after a successful run, once nothing writes the log any more
    return code;
}
