// CuiRuntime.h -- runs the CUI (the UI library, CuiManager, the SwgCui login / character-select screens) inside SwgClient_r.
//
// The module owns the host bindings (SwgCuiLoginHost, CuiMediatorHost, CuiIoWin::Services) and the login network (LoginFlow behind GameNetwork's role).
// Credentials are typed by the user into the login page; this module never reads, stores or logs them beyond handing them to the LoginFlow once.
#ifndef SWG_SWGCLIENT_CUIRUNTIME_H
#define SWG_SWGCLIENT_CUIRUNTIME_H

#include <string>

class ConfigFile;
class TreeFile;

namespace CuiRuntime
{
    struct Options
    {
        Options() : startWithSplash(true), selfTestServer(false), config(nullptr), files(nullptr) {}
        bool startWithSplash;          // false: go straight to the login page (--cui-no-splash)
        bool selfTestServer;           // --cui-selftest-server: a login server and a connection server on 127.0.0.1 (CuiSelfTestServer), the login page points at it
        const ConfigFile *config;
        const TreeFile *files;
    };

    // Installs everything; false (logged) when the root page cannot be loaded.  Graphics, the IoWinManager and LocalizationManager must be up.
    bool install(const Options &options);
    bool isInstalled();
    struct RunOptions
    {
        RunOptions() : smoke(false), smokeFrames(120), noInput(false), selfTest(false), selfTestServer(false), config(nullptr) {}
        bool smoke;          // stop after smokeFrames frames
        int smokeFrames;
        bool noInput;        // DirectInput is not installed
        bool selfTest;       // --cui-selftest: scripted keyboard and mouse input on the login page (dummy text, nothing is sent), the text fields are checked
        bool selfTestServer; // --cui-selftest-server: the whole login against the loopback servers: type, Finish, the character list, Next, SelectCharacter
        const ConfigFile *config;
    };
    // the Game loop (Os::update, DirectInput, IoWinManager::processEvents with the CuiIoWin on top, CuiManager::update, IoWinManager::draw -> CuiIoWin::draw ->
    // CuiManager::render, present) until the window closes, Game::setDone or the smoke frame budget; returns the exit code (0 ok, 7 failure)
    int run(const RunOptions &options);
    // one frame of the part of the runtime that is not CuiManager::update (the login network pump, the pending transitions); called by the Game loop hook
    void update(float elapsedSeconds);
    void shutdown();

    // --cui together with --world-replay.  The replay installs Game itself; these are what CuiRuntime::run does right after Game::install (the managers and bindings that
    // need the game) and the per frame CuiManager::update step the Game loop calls (WorldReplayOptions::afterGameInstall / uiUpdate)
    void installGameDependents();
    // installGameDependents plus the fullscreen loading page the login flow turns on when the character is chosen (SwgCuiAvatarSelection(1)): the scene change shows it
    // CuiRuntime::update turns it off when the scene has loaded
    void prepareWorldReplay();
    void uiUpdate(float elapsedSeconds);
    // With --cui --space-flight (the loading screens run): the fullscreen loading page that is up -- "" when none, else "page=LoadingGround;..." / "page=LoadingSpace;..."
    // with what the page shows (texts, picture resources, the pie value) and SwgCuiManager's space loading flag (the special first page)
    std::string describeLoadingPage();
    // With --cui --space-flight: probes of the user interface for the flight's report (test infrastructure, no original counterpart).  "keys": CuiIoWin's input state
    // (keyboard / pointer claims, the modal chat preference of the scene type, the focused leaf widget, the IoWin on top); "hud": the HUD's enabled selection boxes with
    // their colours; "zonemap": the space zone map window (active, scene)
    std::string describeSpaceUi(const std::string &what);
    // an action of the CuiActionManager with a narrow parameter string, as a key binding's "/ui action <id> <params>" performs it
    bool performUiAction(const std::string &id, const std::string &params);

    // the page / mediator the user is looking at (diagnostics, smoke test): the name of the last mediator activated through the runtime, "" before the first
    const std::string &currentScreen();
    // true after the user logged in, picked a cluster and a character and the connection server accepted the selection (the scene start is next)
    bool characterSelected();
}

#endif
