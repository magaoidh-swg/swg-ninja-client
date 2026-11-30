// SwgCuiCoreHost.h -- the seams between the swgClientUserInterface layer that owns the game flow (SwgCuiManager, SwgCuiHudFactory, SwgCuiGameMenu,
// CuiMessageQueueManager, the loading screen data picker) and the libraries that own what it calls.
//
// Every hook documents the original function it stands for.  The record is process-wide (the original keeps all of this in statics).
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CORE_SWGCUICOREHOST_H
#define SWG_CLIENT_SWGUSERINTERFACE_CORE_SWGCUICOREHOST_H

#include "NetworkId.h"
#include "Unicode.h"

#include <functional>
#include <set>
#include <string>

class InputMap;
class MessageQueue;
namespace MessageDispatch { class MessageBase; }

namespace SwgCuiCoreHost
{
    struct Services
    {
        // ---- Game (src/client/game/core/Game.cpp) -----------------------------------------------------------------------------------------------------------
        std::function<bool()> isSpaceInterface;
        std::function<bool()> isSceneLoading;
        std::function<bool()> isSameCharacterAsLast;
        std::function<void()> setDone;
        std::function<void()> cleanupScene;
        std::function<void()> scheduleSceneCleanup;
        std::function<void()> announceSceneChanged;
        std::function<int()> getHudSceneType;                 // 3 before the first scene
        std::function<bool(const std::string &sceneId)> isSpaceSceneId;

        // the "scene changed" clean up and "game start" calls of SwgCuiManager, in the order of the original -
        std::function<void()> resetInventoryState;            // CuiInventoryState: the saved states are unflagged
        std::function<void()> resetChatRooms;                // CuiChatRoomManager::reset (bound by SwgCuiCoreBindings)
        std::function<void()> resetResourceIcons;
        std::function<void()> resetDraftSchematics;
        std::function<void()> clearLastRegion;
        std::function<void()> saveUserOptions;
        std::function<void(const std::string &fileName)> setUserOptionsFileName;
        std::function<void()> customerServiceGameStart;
        std::function<void()> communityGameStart;
        std::function<void()> chatLogGameStart;
        std::function<void()> resetShipWeaponGroups;
        std::function<void(int)> setActionManagerSceneType;   // CuiActionManager::setSceneType: 0 ground, 1 space, -1 none
        std::function<void()> resetAwayFromKeyboard;
        std::function<void()> loadClientText;
        std::function<void()> loadMatchMakingSettings;
        std::function<void()> stopSounds;                     // Audio::stopSound over one second (the fade out the wait below lasts for)
        std::function<void(float elapsedSeconds)> alterAudio; // Audio::alter without a listener
        // every status panel whose target is the message's source is told (the message is the GameMessageEnvelope the listener got
        // the hook unpacks it)
        std::function<void(const MessageDispatch::MessageBase &message)> mfdStatusUpdate;
        // the string table name of the special first loading page a UI file can name (CuiLayer's loader extension); empty = none
        std::function<std::string()> getSpecialLoadingTable;

        // the avatar creation: SwgCuiAvatarCreationHelper::install (its listener of ClientCreateCharacterSuccess / Failed / RandomNameResponse ...) and remove
        std::function<void()> installAvatarCreationHelper;
        std::function<void()> removeAvatarCreationHelper;

        // SwgCuiHudFactory (and the helpers it calls)
        std::function<void(const std::string &prefix)> setCuiSettingsPrefix;   // CuiSettings: "" for the ground interface, "space_" for the space interface
        std::function<void()> loadCuiSettings;               // CuiSettings: the character's saved window states
        std::function<void()> loadCuiPreferences;             // CuiPreferences: defaults + the joystick check
        std::function<void(const char *name, bool activate)> setImeIndicator;   // CuiIMEManager: the IME indicator window of the interface kind
        std::function<void(bool space)> updateHudCursor;      // UIManager::SetCursorSet: the cursor texture set of the interface kind
        std::function<void()> resetGroundInputScheme;         // GroundScene: the input scheme of the scene's player is created again

        // ---- text and commands ----------------------------------------------------------------------------------------------------------------------------------
        std::function<void(const std::string &text)> printToChat;   // the narrow text as a chat window line
        std::function<void(const std::string &command, const NetworkId &target, const Unicode::String &params)> enqueueCommand;
        std::function<std::string()> formatCurrentDate;       // CuiUtils::FormatDate(GetSystemSeconds) as narrow text

        // CuiMessageQueueManager
        std::function<InputMap *()> getGameInputMap;          // Game::getGameInputMap: the ground scene's input map (null without a GroundScene)
        std::function<MessageQueue *()> getGameMessageQueue;  // Game -> GroundScene: the message queue of the current camera's input map (null without one)
        // the key binding text of an input map command (the controls menu's CuiKeymap code); false when the command is unknown or unbound
        std::function<bool(InputMap &inputMap, const std::string &commandName, Unicode::String &binding)> getInputMapKeyBinding;
    };

    // The process-wide record, for the application (SwgCuiCoreBindings) and the tests to fill in.
    Services &services();
    // all hooks off and the UNIMPLEMENTED log cleared
    void reset();

    // The first use of a missing hook is recorded here (and in the log); tests inspect it.
    void reportUnimplemented(const char *what);
    const std::set<std::string> &unimplementedReports();
    void clearUnimplementedReports();

    // Typed helpers: call the hook when it is installed, else report once and answer the neutral value.
    bool isSpaceInterface();
    bool isSceneLoading();
    bool isSameCharacterAsLast();
    int getHudSceneType();
    // uses the hook when it is installed, else the same test the original makes (the first six characters equal "space_", ignoring case)
    bool isSpaceSceneId(const std::string &sceneId);
    // runs a void hook if installed, else reports `name` once
    void call(const std::function<void()> &hook, const char *name);
}

#endif
