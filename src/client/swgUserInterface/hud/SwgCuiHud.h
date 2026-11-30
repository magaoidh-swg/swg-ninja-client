// SwgCuiHud.h -- the root HUD mediator: the game workspace (the movable windows), the aiming reticle and cursor, the selection boxes drawn around the hovered, targeted
// and grouped objects, and the mouse handling that opens the radial menu / selects a target.  SwgCuiHudGround is the ground flavour (one conversation UI, the window manager and
// the action handler); SwgCuiHudSpace is the space one.
//
// Layout (0x1e0 bytes): CuiMediator 0x84 | +84 UIEventCallback | +88 bool pointerEnabled | +8c CuiWorkspace * | +ac UIWidget * selection boxes [57] (0 hover, 1 look-at target, 2 first
//   defender, 3 .. 34 mission critical objects, 35 unused, 36 .. 55 the group's ships, 56 unused) | +190 UINotification watcher of +194 | +194 Object * hovered object | +198 SwgCuiHudAction * | +19c/+1a0 int the screen
//   point of the last pick | +1a4 SwgCuiHudWindowManager * | +1a8 CuiDragInfo * | +1ac bool interactive | +1b0 UICursor * reticle cursor | +1b4 UIImage * "reticleImage" | +1b8 UINotification
//   watcher of +1bc | +1bc Object * radial target | +1c0 bool radial pending | +1c4 float radial refresh time | +1c8 float radial stamp | +1cc/+1d0 int radial menu point | +1d4 std::string
//   the allowed drop types | +1e0 (SwgCuiHudGround) the conversation UI.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_HUD_SWGCUIHUD_H
#define SWG_CLIENT_SWGUSERINTERFACE_HUD_SWGCUIHUD_H

#include "CuiMediator.h"
#include "NetworkId.h"
#include "SwgCuiHudServices.h"
#include "UIEventCallback.h"

#include <string>

class CuiWorkspace;
class UIImage;
class UIPage;
class UIWidget;

class SwgCuiHud : public CuiMediator, public UIEventCallback
{
public:
    static const int kNumSelectionBoxes = 0x39;
    static const int kHoverBox = 0;                 // +0xac
    static const int kTargetBox = 1;                // +0xb0: the look-at target
    static const int kDefenderBox = 2;              // +0xb4: the first defender
    static const int kFirstMissionBox = 3;          // +0xb8: the mission critical objects (space mode)
    static const int kNumMissionBoxes = 32;
    static const int kFirstShipGroupBox = 36;       // +0x13c: the group members' ships (space mode)
    static const int kNumShipGroupBoxes = 20;

    // The window manager (SwgCuiHudWindowManager[Ground], vtable slot 1 is its per-frame update) and the action handler (SwgCuiHudAction[Ground]) the
    // derived HUD creates and hands over (the setters); the HUD owns them and deletes them.
    class WindowManager
    {
    public:
        virtual ~WindowManager() {}
        virtual void update() = 0;
        // the other calls the HUD makes on the object at +0x1a4: performActivate -> SwgCuiHudWindowManager::activate (only while the HUD is
        // interactive), performDeactivate (whenever there is one), and the tail of update -> SwgCuiHudWindowManager::update(float)
        // (while interactive).  The defaults do nothing, so a window manager that has no use for them (the test ones) still derives from this class.
        virtual void activate() {}
        virtual void deactivate() {}
        virtual void update(float deltaTimeSecs) { (void)deltaTimeSecs; }
        // SwgCuiHudWindowManager::startChat (CuiWorkspace::focusMediator on the chat window, then its updateInput(true, force, false)); called by OnMessage
        virtual void startChat(bool force) { (void)force; }
    };
    class ActionHandler
    {
    public:
        virtual ~ActionHandler() {}
    };

    explicit SwgCuiHud(UIPage &page);
    void setWindowManager(WindowManager *windowManager);
    void setActionHandler(ActionHandler *actionHandler);
    WindowManager *getWindowManager() const { return m_windowManager; }
    ActionHandler *getActionHandler() const { return m_actionHandler; }

    virtual void update(float deltaTimeSecs);
    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);             // UIEventCallback slot 0

    void setInteractive(bool b);
    bool isInteractive() const { return m_interactive; }
    void setPointerEnabled(bool b) { m_pointerEnabled = b; }                      // +0x88
    bool getPointerEnabled() const { return m_pointerEnabled; }

    CuiWorkspace *getWorkspace() const { return m_workspace; }
    const NetworkId &getHoveredId() const { return m_hovered; }
    UIWidget *getSelectionBox(int index) const { return m_boxes[index]; }
    UIImage *getReticle() const { return m_reticle; }
    const std::string &getSettingsPath() const { return m_settingsPath; }

    // merges `rect` (left, top, right, bottom) with the clip: the part outside the clip is pulled to the midpoint, a rect smaller than `minimum` (width, height) grows to
    // it around its centre; true when the result overlaps the clip.
    static bool clampRect(int *rect, const int *clip, const int *minimum);

    // the "select target" key.  `pressed` is true on the press and false on the release.
    void selectTargetKey(bool pressed);
    void selectTargetTabbed(bool pressed);                                       // used when the tab-targeting preference is on
    void selectTargetRadial(bool pressed);                                       // used otherwise: the radial menu opens on the target

    // the screen position of the object's centre (false: not on screen)
    bool getObjectScreenPosition(const NetworkId &id, UIPoint &position) const;

    bool isRadialPending() const { return m_radialPending; }
    void cancelRadial() { m_radialPending = false; }

protected:
    virtual ~SwgCuiHud();
    virtual void performActivate();
    virtual void performDeactivate();

    void updateObjectTags(const NetworkId &hovered, const NetworkId &player);
    NetworkId pickObject(const NetworkId &player);                               // through the service
    // the box part: projects the object, clamps the rect into the page less 16 pixels and, when it is on screen, enables
    // the box and moves it there; true when the box was placed
    bool showBox(int index, const NetworkId &id, int *top = nullptr);   // *top: the clamped rect's top (the argument)

    CuiWorkspace *m_workspace;                                                   // +8c
    ActionHandler *m_actionHandler;                                              // +198
    WindowManager *m_windowManager;                                              // +1a4
    UIWidget *m_boxes[kNumSelectionBoxes];                                       // +ac
    NetworkId m_hovered;                                                         // +194 (the original watches the Object *)
    int m_pickX;                                                                 // +19c
    int m_pickY;                                                                 // +1a0
    bool m_interactive;                                                          // +1ac
    UIBaseObject *m_reticleCursor;                                               // +1b0 (UIManager::GetObjectFromPath("/styles.cursors.reticle_default", cursor))
    UIImage *m_reticle;                                                          // +1b4
    NetworkId m_radialTarget;                                                    // +1bc
    bool m_radialPending;                                                        // +1c0
    float m_radialRefreshTime;                                                   // +1c4
    float m_radialStamp;                                                         // +1c8
    UIPoint m_radialPoint;                                                       // +1cc / +1d0
    std::string m_settingsPath;                                                  // 1d4 (built by from Game::getPlayerPath)
    bool m_pointerEnabled;                                                       // +88
    UIWidget *m_selectionBoxTemplate;
};

#endif
