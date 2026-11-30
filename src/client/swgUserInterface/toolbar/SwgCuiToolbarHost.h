// SwgCuiToolbarHost.h -- the seams between the HUD toolbar package (SwgCuiToolbar, SwgCuiButtonBar, SwgCuiAttributeModifiers, SwgCuiHudActionGround,
// SwgCuiHudWindowManager(Ground)) and the packages that own what they call: the Game singleton and the player objects (Game::getPlayerCreature
// getConstPlayerObject, isHudSceneTypeSpace), CuiPreferences, CuiSettings, CuiActionManager (no class in this repository yet), the UI effector
// system (UIEffector::Execute / Cancel: the UI library has no effector class yet), CuiSystemMessageManager (sendFakeSystemMessage)
// CuiPersistentMessageManager (hasNewMail), the input map and the command executor (CuiMessageQueueManager) and the mediators the
// window manager creates directly (SwgCuiChatWindow, SwgCuiTargets, SwgCuiCombatQueue, SwgCuiIncap, SwgCuiSystemMessage belong to other packages and are reached
// through factory hooks).
// Nothing here is a stand-in for behaviour: when a hook is not installed the call does nothing and the first use of each missing hook is logged as UNIMPLEMENTED
// (SwgCuiToolbarHost::unimplementedReports()).
#ifndef SWG_CLIENT_SWGUSERINTERFACE_TOOLBAR_SWGCUITOOLBARHOST_H
#define SWG_CLIENT_SWGUSERINTERFACE_TOOLBAR_SWGCUITOOLBARHOST_H

#include "Unicode.h"

#include <functional>
#include <memory>
#include <set>
#include <string>
#include <vector>

class Callback;
class CuiDragInfo;
class CuiMediator;
class CuiWorkspace;
class NetworkId;
class SwgCuiHud;
class SwgCuiHudWindowManager;
namespace MessageDispatch { class Callback; class MessageBase; }
class UIBaseObject;
class UIPage;
class UIWidget;
struct UIColor;

namespace SwgCuiToolbarHost
{
    // the CuiAction interface (clientUserInterface/CuiAction.h): what CuiActionManager calls for an action id
    class Action
    {
    public:
        virtual ~Action() {}
        virtual bool performAction(const std::string &id, const Unicode::String &params) const = 0;     // vtable slot 1
    };

    struct Services
    {
        // ---- the player / game state ------------------------------------------------------------------------------------------------------------------
        // Game::getPlayerCreature -> getInventoryObject -> ContainerInterface::getVolumeContainer: the inventory's volumes
        // (VolumeContainer +0x20 current, +0x24 total).  False when there is no player, no inventory or no volume container.
        std::function<bool(int &currentVolume, int &totalVolume)> getInventoryVolume;
        std::function<int()> getInventoryOverloadMargin;               // the volume over the limit at which movement stops
        std::function<bool()> hasNewMail;                              // CuiPersistentMessageManager::hasNewMail
        std::function<int()> getQuestCount;                            // Game::getConstPlayerObject -> PlayerObject; 0 without a player
        std::function<bool()> isHudSceneTypeSpace;                     // the scene is a space scene
        std::function<bool()> isSpaceScene;                            // the scene type the window manager passes to the toolbar
        std::function<void(const Unicode::String &text)> showSystemStatusString;   // CuiSystemMessageManager::sendFakeSystemMessage

        // ---- CuiPreferences ("showModifiersWindow": setter, getter, the change Callback) --------------------------------------------------------------
        std::function<bool()> getShowModifiersWindow;
        std::function<void(bool)> setShowModifiersWindow;
        std::function<Callback *()> getPreferencesCallback;
        std::function<Callback *()> getKeybindingCallbackPreferences;  // the callback the toolbar's key binding receiver is attached to
        std::function<Callback *()> getKeybindingCallbackInputMap;     // null when the game has no input map yet

        // ---- CuiSettings (the settings of a mediator, by owner name) ------------------------------------------------------------------------------------------
        std::function<void(const std::string &owner, const std::string &name, int value)> settingsSaveInteger;
        std::function<void(const std::string &owner, const std::string &name, const std::string &value)> settingsSaveData;
        std::function<bool(const std::string &owner, const std::string &name, int &value)> settingsLoadInteger;
        std::function<bool(const std::string &owner, const std::string &name, std::string &value)> settingsLoadData;

        // ---- CuiActionManager (no class in the repository: the action registry) ---------------------------------------------------------------------------
        std::function<void(const std::string &id, Action *action, bool)> addAction;
        std::function<void(Action *action)> removeAction;
        std::function<void(const std::string &id, const Unicode::String &params)> performAction;

        // ---- commands, input map ------------------------------------------------------------------------------------------------------------------------
        std::function<bool(const CuiDragInfo &item)> performDragInfo;                   // CuiMessageQueueManager::executeCommandByName / ByString / the radial default action
        // the input map's command text for a command name ("CMD_" style names of the game input map); false when there is none
        std::function<bool(const std::string &commandName, std::string &text)> getInputMapCommandText;
        // on Game::getGameInputMap: the key binding of a command ("CMD_uiToolbarSlot03"); false when unbound.  `available` is false without an input map.
        std::function<bool(const std::string &command, Unicode::String &binding)> getKeyBindingString;
        std::function<bool()> hasGameInputMap;                                          // Game::getGameInputMap() != 0

        // the local player creature's command list (CreatureObject +0x2ac, std::find) holds `commandName`; SwgCuiToolbar::onCommandRemoved keeps the
        // toolbar entries of a command the player still has.  (The command table test of uses CommandTable directly.)
        std::function<bool(const std::string &commandName)> playerHasCommand;
        std::function<void(const std::string &commandName)> showCommandAcquiredMessage;   // ui_skl:command_acquired_prose
        std::function<void(const std::string &response)> sendNewbieTutorialResponse;   // GameNetwork::send of NewbieTutorialResponse

        // ---- the HUD window managers ------------------------------------------------------------------------------------------------------------------------
        std::function<bool()> getShowNetStatus;                         // CuiPreferences
        std::function<bool()> getShowExpMonitor;
        std::function<bool()> getShowWaypointMonitor;
        std::function<bool()> isDebugInfoPageEnabled;
        std::function<float()> getHudOpacity;
        std::function<void(const char *name)> activateImeIndicator;     // vtable +0x44
        // the mediators of other packages that the window manager constructs directly: kind is "SwgCuiSystemMessage" (flag: noob window), "SwgCuiTargets"
        // "SwgCuiCombatQueue", "SwgCuiIncap", "SwgCuiChatWindow", "SwgCuiGroundRadar", "SwgCuiAllTargetsGround"
        // "SwgCuiStatusGround" (cast of the "MfdStatusPage" mediator), "SwgCuiGroup"; null when the package is not present
        std::function<CuiMediator *(const char *kind, UIPage &page, bool flag)> createHudMediator;
        std::function<void(CuiMediator &status)> setStatusPlayer;       // the status mediator's vtable +0x34 with Game::getPlayer
        // follow-up calls on windows of other packages (survey, ship choose / view, droid command, group loot lottery, permission list, consent, structure placement ...)
        std::function<void(const char *what, CuiMediator *mediator, const NetworkId &a, const NetworkId &b)> windowAction;
        std::function<CuiMediator *(const char *kind, const NetworkId &a, const NetworkId &b)> createWindow;   // creates (or finds) the window in the game workspace
        std::function<bool(const NetworkId &id)> objectExists;           // NetworkIdManager::getObjectById -> asClientObject
        std::function<bool(const NetworkId &id)> isShipObject;           // asClientObject (+0x44) -> asShipObject (+0x78) (spawnShipView)
        std::function<void(const NetworkId &id)> requestObject;          // controller message 0x43c (generic NetworkId, flags 0xb) of the player creature
        std::function<bool(const MessageDispatch::MessageBase &message)> handleHudMessage;   // the server messages the window manager forwards (survey, consent, permission list ...)
        // the follow-ups the original performs on the window manager's OWN workspace (+0x28), not on the global game workspace
        // (permission list: findMediatorByType / createInto / addMediator / focusMediator on *(this + 0x28)).  The window manager offers such a message here
        // first, with its workspace; true = handled.  Without it the message falls through to handleHudMessage (which uses the game workspace).
        std::function<bool(const MessageDispatch::MessageBase &message, CuiWorkspace &workspace)> handleWorkspaceMessage;
        std::function<void()> doSurvey;                                  // CuiSurveyManager::doSurvey
        // the survey part of SwgCuiHudWindowManagerGround::update: with a procedural terrain (TerrainObject, dynamic_cast of its appearance) and a
        // player, the survey window of the workspace (+0x28, findMediatorByType) that is active (+0x1c & 0x800) and has a survey redraws its
        // map (SwgCuiSurvey::updateMap).  Bound by the survey package.
        std::function<void(CuiWorkspace *workspace)> updateSurveyWindow;
        // the terminal search of the "shipChoose" branch: ClientWorld::findObjectsInRange around the player creature
        // then -- when Game::getPlayer is not NULL -- the nearest object of GOT_terminal_space 0x400b.  The answer tells the action what the original
        // did next: STS_noPlayer = nothing at all, STS_none = the "You must be near a terminal to do this." system message, STS_found = the request and the window.
        enum SpaceTerminalSearch { STS_noPlayer = -1, STS_none = 0, STS_found = 1 };
        std::function<SpaceTerminalSearch(float range, NetworkId &terminal)> findClosestSpaceTerminal;
        std::function<void(const NetworkId &terminal)> sendSpaceTerminalRequest;   // controller message 0x41c (CM_spaceTerminalRequest), SEND | RELIABLE | DEST_SERVER (0x83)
        std::function<void(const Unicode::String &text)> sendFakeSystemMessage;    // CuiSystemMessageManager::sendFakeSystemMessage

        // the window spawns the HUD action router asks the window manager for (community, character sheet, ...): the window of another library is
        // found in the workspace and toggled, else created, centred, added, activated, focused and enabled; false when the host does not know `window`
        std::function<bool(const char *window, SwgCuiHudWindowManager &windowManager)> toggleHudWindow;

        // the routes of the base router that open or toggle windows and managers of other packages (gameMenuActivate, planetMap, holocron, the pointer / object name
        // key pairs, chat bubbles, console, the mission browser refresh, service, ticket submission, harassment message, new macro, mission details, command browser ...).  The router calls it
        // first; true = the id was handled here (the router answers true), false = the router goes on with its own routes.  Bound by GroundHudBindings (GroundHudRoutes.cpp).
        std::function<bool(const std::string &id, const Unicode::String &params, SwgCuiHud *hud, SwgCuiHudWindowManager *windowManager)> routeAction;

        // ---- SwgCuiHudWindowManager::update(float) / toggleInventory and the transceivers of activate -------------------------------------------------
        std::function<int()> getFrameNumber;                            // Graphics::getFrameNumber: compares it with the frame stamp at +0x2c
        std::function<void(CuiMediator &combatQueue)> updateCombatQueueTarget;   // SwgCuiCombatQueue::updateTargetName (while the queue is active)
        std::function<void()> showInspectTarget;                        // the object of the global inspect target id gets the examine line of the system message
        std::function<bool(const NetworkId &object)> isNestedInventory;   // CuiInventoryManager::isNestedInventory (the player's inventory, nested or not)
        std::function<CuiMediator *()> findSelectedInventory;           // SwgCuiInventory::findSelectedInventoryPage
        std::function<CuiMediator *(const NetworkId &container, const std::string &slotName)> findInventoryByContainer;
        std::function<void(const NetworkId &container, const std::string &slotName, std::vector<CuiMediator *> &out)> findInventoriesByContainer;
        // SwgCuiInventory::createInto below the workspace page (the window manager adds the result to the workspace)
        std::function<CuiMediator *(CuiWorkspace &workspace, const NetworkId &container, const std::string &slotName, bool usePaperDoll)> createInventoryWindow;
        std::function<void(CuiMediator &inventory, const NetworkId &container, const std::string &slotName)> setInventoryContainer;   // SwgCuiInventory::setContainer
        std::function<void(CuiMediator &inventory, bool sendClose)> setInventorySendClose;    // SwgCuiInventory::setSendClose
        // connects the nine transceiver callbacks to window manager's members (CuiInventoryManager's ItemOpenRequest / ItemOpenRequestNewWindow / ItemCloseAllInstances
        // queueOpenContainer / queueCloseContainer, the secure trade begin -> setTradePending ...).  The result is kept by the window manager until it is destroyed (after the callback)
        std::function<std::shared_ptr<void>(MessageDispatch::Callback &callback, SwgCuiHudWindowManager &manager)> connectWindowCallbacks;

        // SwgCuiHudWindowManager::startChat -- the chat window's updateInput(true, force, false) (the window class lives in another library)
        std::function<void(CuiMediator &chatWindow, bool force)> focusChatInput;
        // the callback of the chat window that the HUD routes startChat / startChatCommand / startChatGroup / startChatTell reach (through the static transceiver
        // in the original): updateInput(true, true, false), then the text goes into Input and the caret to its end.  the production binding emits the message
        // (SwgCuiChatMessages::emitChatStartInput), so the receiver of EVERY chat window runs; `chatWindow` is only the proof that the HUD made a chat window
        std::function<void(CuiMediator &chatWindow, const Unicode::String &text)> startChatText;
        // the text startChatReply hands to that callback, "/tell <last sender> " built by the branch from CuiInstantMessageManager::getLastChatId
        // and the cluster name (GameNetwork); unset: the route logs UNIMPLEMENTED.  Answers whether there was a last sender: without one the original
        // still hands "/tell  " to the chat window but the action answers false (xor al,al)
        std::function<bool(Unicode::String &text)> getReplyChatText;

        // ---- the effector system (no UIEffector class in the UI library yet) -----------------------------------------------------------------------------
        std::function<void(UIBaseObject &effector)> executeEffector;   // UIEffector::Execute
        std::function<void(UIBaseObject &effector)> cancelEffector;    // UIEffector::Cancel
        std::function<UIBaseObject *(const UIColor &color, float duration)> createColorEffector;     // UIColorEffector constructor
    };

    Services &services();                                     // process-wide; filled in by the application / tests
    void reset();                                             // all hooks off, UNIMPLEMENTED log cleared
    // Logs "UNIMPLEMENTED: <what>" once per distinct text (to stderr) and keeps the set for tests.
    void reportUnimplemented(const char *what);
    const std::set<std::string> &unimplementedReports();
    void clearUnimplementedReports();

    // the wrappers every class of the package goes through (hook, else the UNIMPLEMENTED log and the neutral answer)
    // UIWidget::ExecuteEffector / CancelEffector of `effector` on `target` (the real calls unless a hook is installed)
    void executeEffector(UIBaseObject *effector, UIWidget *target);
    void cancelEffector(UIBaseObject *effector, UIWidget *target);
    void settingsSaveInteger(const std::string &owner, const std::string &name, int value);
    void settingsSaveData(const std::string &owner, const std::string &name, const std::string &value);
    bool settingsLoadInteger(const std::string &owner, const std::string &name, int &value);
    bool settingsLoadData(const std::string &owner, const std::string &name, std::string &value);
    void addAction(const std::string &id, Action *action);
    void removeAction(Action *action);
    void performAction(const std::string &id, const Unicode::String &params);
}

#endif
