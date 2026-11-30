// SwgCuiToolbar.h -- the action bar: panes (tabs) of 24 slots, each holding a command, a macro or an item; clicking a slot or pressing its hotkey performs the entry;
// entries are dragged in and out, removed or described from a context menu, saved per character and filled with the character's commands when it is new.
//
// Original layout (0x108 bytes): CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 Receiver (0xc) | +0x94 volumePage | +0x98 tabs | +0x9c action | +0xa0 panes
// (vector<vector<CuiDragInfo>> *) | +0xa4 draggingPane | +0xa8 draggingSlot | +0xac dragCounter | +0xb0 popupPoint | +0xb8 popupSlot | +0xbc sampleItemPage |
// +0xc0 sampleSeparatorWidget | +0xc4 Callback * | +0xc8 iconMargin (rect) | +0xd8 effectorUse | +0xdc effectorUseChild | +0xe0 sendEquipToolbar | +0xe4 volumeKeyBindings |
// +0xe8 textPane | +0xec mouseDownOnSlot | +0xf0 lastSize | +0xf8 palIconFlashColor | +0xfc sampleItemButton | +0x100 playerIsSetup | +0x101 toolbarHasLocalSettings |
// +0x104 sceneType.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_TOOLBAR_SWGCUITOOLBAR_H
#define SWG_CLIENT_SWGUSERINTERFACE_TOOLBAR_SWGCUITOOLBAR_H

#include "CuiDragInfo.h"
#include "CuiMediator.h"
#include "Receiver.h"
#include "SwgCuiToolbarHost.h"
#include "UIEventCallback.h"
#include "UILowerString.h"

#include <string>
#include <vector>

class UIBaseObject;
class UIButton;
class UIPage;
class UIPopupMenu;
class UIText;
class UITabbedPane;
class UIVolumePage;
class UIWidget;
namespace MessageDispatch { class Callback; }

class SwgCuiToolbar : public CuiMediator, public UIEventCallback, public MessageDispatch::Receiver
{
public:
    static const int DefaultPaneCount = 6;                 // f6b140(…, 6)
    static const int DefaultItemCountPerPane = 24;

    typedef std::vector<CuiDragInfo> ToolbarItemPane;
    typedef std::vector<ToolbarItemPane> ToolbarItemPaneVector;

    explicit SwgCuiToolbar(UIPage &page, bool spaceScene);     // `spaceScene` = Game::isSpaceScene, the index of the active toolbar table

    // the active toolbar of a scene type (the table: [scene] = {key binding receiver, toolbar})
    static SwgCuiToolbar *getActiveToolbar(bool spaceScene);

    // ---- UIEventCallback ----------------------------------------------------------------------------------------------------------------------------------
    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);
    virtual void OnPopupMenuSelection(UIWidget *context);
    virtual void OnTabbedPaneChanged(UIWidget *context);
    virtual void OnVolumePageSelectionChanged(UIWidget *context);
    // ---- Receiver ---------------------------------------------------------------------------------------------------------------------------------------
    virtual void receiveMessage(const MessageDispatch::Emitter &source, const MessageDispatch::MessageBase &message);
    // ---- CuiMediator -------------------------------------------------------------------------------------------------------------------------------------
    virtual void update(float deltaTimeSecs);
    virtual void saveSettings() const;
    virtual void loadSettings();

    void nextPane();
    void prevPane();
    void switchToPane(int pane);
    int getCurrentPane() const;
    bool performToolbarAction(int slot);                                               // the original returns nothing

    CuiDragInfo *getToolbarItem(int pane, int slot);
    CuiDragInfo *getToolbarItem(int slot);                                             // the current pane; selects pane 0 when none is selected
    void setToolbarItem(int pane, int slot, const CuiDragInfo &item);
    UIWidget *getToolbarItemWidget(int slot) const;
    int discoverToolbarSlot(UIWidget *widget) const;
    UIWidget *createToolbarWidget(const CuiDragInfo &item);
    void populateSlot(int slot);
    void repopulateSlots();
    void clearWidgets();
    void setupTabData();
    void updateFromSizes();
    void setupDefaults();
    void updateKeyBindings();

    // the CommandAdded / CommandRemoved / PlayerSetup transceivers.  The messages carry a CreatureObject; here the caller says whether it is
    // the local player and passes the plain data the handlers read.
    // the command table test: a known command with visibleToClients >= 2
    static bool isToolbarCommand(const std::string &commandName);
    void onCommandAdded(bool isLocalPlayer, const std::string &commandName);
    void onCommandRemoved(bool isLocalPlayer, const std::string &commandName);
    // `playedTimeSeconds` = PlayerObject played time; `commands` = the creature's command list (CreatureObject +0x2ac)
    void onPlayerSetup(bool isLocalPlayer, bool gameFlagNotSetup, int playedTimeSeconds, const std::vector<std::string> &commands);
    void onMacrosChangedReset();                                                       // repopulateSlots
    void onMacrosChangedReset(const bool &);                                           // the form MessageDispatch::Callback connects (ClientMacroManager::Messages::Changed / Reset)

    // the key binding callback receiver (KeybindingChangedCallbackReceiver, vtable): re-reads the binding texts
    void onKeybindingsChanged() { updateKeyBindings(); }

    const ToolbarItemPaneVector &getPanes() const { return *m_toolbarItemPanes; }
    UIVolumePage *getVolumePage() const { return m_volumePage; }
    UITabbedPane *getTabs() const { return m_tabs; }
    UIText *getTextPane() const { return m_textPane; }
    bool getSendEquipToolbar() const { return m_sendEquipToolbar; }
    bool isPlayerSetup() const { return m_playerIsSetup; }
    bool hasLocalSettings() const { return m_toolbarHasLocalSettings; }
    int getMouseDownOnSlot() const { return m_mouseDownOnSlot; }
    const UISize &getLastSize() const { return m_lastSize; }
    int getPopupSlot() const { return m_popupSlot; }
    SwgCuiToolbarHost::Action *getAction() const;
    UIBaseObject *getEffectorUse() const { return m_effectorUse; }

protected:
    virtual ~SwgCuiToolbar();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    class SwgCuiToolbarAction;
    class KeybindingChangedCallbackReceiver;
    class ActionOwner;

    SwgCuiToolbar();
    SwgCuiToolbar(const SwgCuiToolbar &);
    SwgCuiToolbar &operator=(const SwgCuiToolbar &);

    UIVolumePage *m_volumePage;                      // +0x94  "volumePage"
    UITabbedPane *m_tabs;                            // 0x98  (the unnamed tabbed pane, path "tabs")
    SwgCuiToolbarAction *m_action;                   // +0x9c
    ToolbarItemPaneVector *m_toolbarItemPanes;       // +0xa0
    int m_draggingPane;                              // +0xa4
    int m_draggingSlot;                              // +0xa8
    int m_dragCounter;                               // +0xac
    UIPoint m_popupPoint;                            // +0xb0
    int m_popupSlot;                                 // +0xb8
    UIPage *m_sampleItemPage;                        // +0xbc  "sampleItemPage"
    UIWidget *m_sampleSeparatorWidget;               // +0xc0  "sampleSeparatorWidget"
    MessageDispatch::Callback *m_callback;           // +0xc4
    UIRect m_iconMargin;                             // +0xc8  property "iconMargin"
    UIBaseObject *m_effectorUse;                     // +0xd8
    UIBaseObject *m_effectorUseChild;                // +0xdc
    bool m_sendEquipToolbar;                         // +0xe0
    UIVolumePage *m_volumeKeyBindings;               // +0xe4  "volumeKeyBindings"
    UIText *m_textPane;                              // +0xe8  "textPane"
    int m_mouseDownOnSlot;                           // +0xec
    UISize m_lastSize;                               // +0xf0
    UILowerString m_palIconFlashColor;               // +0xf8  from property "iconFlashColor"
    UIButton *m_sampleItemButton;                    // +0xfc  "sampleItemButton"
    bool m_playerIsSetup;                            // +0x100
    bool m_toolbarHasLocalSettings;                  // +0x101
    bool m_spaceScene;                               // +0x104
    KeybindingChangedCallbackReceiver *m_keybindingReceiver;    // the entry of the static table + scene * 8
};

#endif
