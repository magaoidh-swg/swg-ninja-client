// SwgCuiHudWindowManager.h -- the HUD's window manager: creates the mediators of the HUD windows (system message windows, targets, toolbar, button bar, combat queue,
// incapacitation, chat) from the pages of the HUD, adds them to the workspace, opens the optional monitor windows, and reacts to the server messages that open or close
// windows (harvester, holocron, structure placement, ticket purchase, newbie tutorial hud elements ...).
//
// Original layout (0x64 bytes): +0 vptr | +4 MessageDispatch::Receiver (0xc) | +0xc chat window | +0x10 status mediator | +0x14 targets | +0x18 toolbar | +0x1c combat queue |
//   +0x20 inventory window | +0x24 button bar | +0x28 CuiWorkspace * | +0x2c int | +0x30 bool connected | +0x34 MessageDispatch::Callback * | +0x38 / +0x39 bool |
//   +0x40 NetworkId | +0x48 / +0x4c heap vectors | +0x50 float hud opacity (-1) | +0x54 .. +0x5b the tutorial flags (open / close character sheet, stat migration,
//   inventory, holocron: the answer the server is waiting for) | +0x5c element being faded | +0x60 fade time.
//
// Not in this class (each needs a window class of another library): the CommandAdded-style transceiver
// callbacks (stat migration, ship
// component management, request-denied prose, queues of pending (id, name) pairs), which the host connects (SwgCuiToolbarHost::connectWindowCallbacks), and the spawn
// helpers of windows of other libraries (permission list, consent).  The ones the window manager has to forward to a
// window of another library go through SwgCuiToolbarHost::handleHudMessage / createWindow / windowAction.  The inventory window spawn is toggleInventory.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_TOOLBAR_SWGCUIHUDWINDOWMANAGER_H
#define SWG_CLIENT_SWGUSERINTERFACE_TOOLBAR_SWGCUIHUDWINDOWMANAGER_H

#include "NetworkId.h"
#include "Receiver.h"
#include "SwgCuiToolbarHost.h"

#include <memory>
#include <string>
#include <vector>

class CuiMediator;
class CuiWorkspace;
class SwgCuiButtonBar;
class SwgCuiToolbar;
class UIBaseObject;
class UIPage;
namespace MessageDispatch { class Callback; }

class SwgCuiHudWindowManager : public MessageDispatch::Receiver
{
public:
    // The tutorial's "answer pending" flags (+0x54 .. +0x5b) in memory order
    enum TutorialFlag
    {
        TF_openCharacterSheet = 0,     // +0x54
        TF_closeCharacterSheet,        // +0x55
        TF_openStatMigration,          // +0x56
        TF_closeStatMigration,         // +0x57
        TF_openInventory,              // +0x58
        TF_closeInventory,             // +0x59
        TF_openHolocron,               // +0x5a
        TF_closeHolocron,              // +0x5b
        TF_count
    };

    SwgCuiHudWindowManager(CuiMediator &hud, CuiWorkspace &workspace);
    virtual ~SwgCuiHudWindowManager();

    virtual void receiveMessage(const MessageDispatch::Emitter &source, const MessageDispatch::MessageBase &message);
    virtual void update();

    void activate();                                                           // connects the messages, enables the workspace, opens the debug page
    void deactivate();
    bool isConnected() const { return m_connected; }

    void updateOpacity();                                                      // the HUD opacity preference -> the workspace's window opacities
    void setElementFade(CuiMediator *element, float duration);                 // ignored for a zero or negative time
    void setStatus(CuiMediator *status) { m_status = status; }
    void toggleWorkspaceWindow(CuiMediator &window);
    // the NewbieTutorialEnableHudElement action on one element: show or hide it (the toolbar and button bar need no "is active" test, the chat window and status do)
    void enableElement(CuiMediator *element, bool enable, bool testActive);

    // ---- update(float) and the container window queues ---------------------------------------------------------------------------------------------
    // One entry of the queues at +0x48 (windows to open, 0x20 bytes: CachedNetworkId, slot name, flag) and +0x4c (windows to close) that the three inventory transceiver
    // callbacks fill and update(float) empties.
    struct PendingContainer
    {
        NetworkId id;
        std::string slotName;
        bool newWindow;
    };
    // called by SwgCuiHud::update while the HUD is interactive (not virtual in the original): with an element fading (the tutorial blink) only the blink runs; else the
    // secure trade window opens (+0x38), the pending inspection is shown (+0x39) and the container queues are worked off
    void update(float deltaTimeSecs);
    void queueOpenContainer(const NetworkId &container, const std::string &slotName, bool newWindow);   // two functions in the original (newWindow false / true)
    void queueCloseContainer(const NetworkId &container, const std::string &slotName);
    void setTradePending() { m_tradePending = true; }
    void setInspectPending(const NetworkId &target);
    bool isTradePending() const { return m_tradePending; }
    bool isInspectPending() const { return m_inspectPending; }
    const std::vector<PendingContainer> &getOpenQueue() const { return m_openQueue; }
    const std::vector<PendingContainer> &getCloseQueue() const { return m_closeQueue; }
    // the inventory window: created on first use (through the host), then closed when it is open, else opened, focused and put in the workspace; `object` (may
    // be null) is shown in it.  The pending newbie tutorial answers go out with it (+0x59 closeInventory / +0x58 openInventory)
    void toggleInventory(const NetworkId &object);
    CuiMediator *getInventory() const { return m_inventory; }

    // CuiWorkspace::focusMediator(workspace, chat window, true), then the chat window's updateInput(true, force, false): the chat input takes the
    // keyboard.  Without a chat window it does nothing.
    void startChat(bool force);

    CuiMediator *getChatWindow() const { return m_chatWindow; }
    CuiMediator *getStatus() const { return m_status; }
    CuiMediator *getTargets() const { return m_targets; }
    SwgCuiToolbar *getToolbar() const { return m_toolbar; }
    CuiMediator *getCombatQueue() const { return m_combatQueue; }
    SwgCuiButtonBar *getButtonBar() const { return m_buttonBar; }
    CuiWorkspace &getWorkspace() const { return *m_workspace; }
    bool getTutorialFlag(TutorialFlag flag) const { return m_tutorialFlags[flag]; }
    void setTutorialFlag(TutorialFlag flag, bool value) { m_tutorialFlags[flag] = value; }
    CuiMediator *getFadingElement() const { return m_fadingElement; }
    float getFadeTime() const { return m_fadeTime; }
    float getOpacity() const { return m_opacity; }

protected:
    CuiWorkspace *m_workspace;                       // +0x28
    CuiMediator *m_chatWindow;                       // +0x0c
    CuiMediator *m_status;                           // +0x10
    CuiMediator *m_targets;                          // +0x14
    SwgCuiToolbar *m_toolbar;                        // +0x18
    CuiMediator *m_combatQueue;                      // +0x1c
    CuiMediator *m_inventory;                        // +0x20
    SwgCuiButtonBar *m_buttonBar;                    // +0x24
    bool m_connected;                                // +0x30
    MessageDispatch::Callback *m_callback;           // +0x34
    float m_opacity;                                 // +0x50 (-1: not applied yet)
    bool m_tutorialFlags[TF_count];                  // +0x54 .. +0x5b
    CuiMediator *m_fadingElement;                    // +0x5c
    float m_fadeTime;                                // +0x60
    int m_frameStamp;                                // 0x2c (set to 0 by the constructor; compares it with the frame number)
    bool m_tradePending;                             // +0x38
    bool m_inspectPending;                           // +0x39
    NetworkId m_inspectTarget;                       // +0x40
    std::vector<PendingContainer> m_openQueue;       // +0x48 (the original heap allocates the vector)
    std::vector<PendingContainer> m_closeQueue;      // +0x4c
    std::shared_ptr<void> m_callbackOwner;           // what SwgCuiToolbarHost::connectWindowCallbacks returned; released after the callback is deleted

private:
    SwgCuiHudWindowManager(const SwgCuiHudWindowManager &);
    SwgCuiHudWindowManager &operator=(const SwgCuiHudWindowManager &);
};

#endif
