// SwgCuiControlsMenu.h -- the key mapping window ("/pda.keymap", factory name "WS_ControlsMenu"): the commands of the game input map by category with their key bindings, delete /
// rebind / reset to the defaults of an input scheme, the input scheme (preset) combo box, and the four input check boxes (mouse mode, modal chat, chase camera, turn strafes).
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CONTROLS_SWGCUICONTROLSMENU_H
#define SWG_CLIENT_SWGUSERINTERFACE_CONTROLS_SWGCUICONTROLSMENU_H

#include "Callback.h"
#include "CuiMediator.h"
#include "Receiver.h"
#include "UIEventCallback.h"

#include <functional>
#include <string>

class CuiControlsMenuBindEntry;
class CuiMessageBox;
class InputMap;
class UIButton;
class UICheckbox;
class UIComboBox;
class UIPage;
class UITable;
class UITableModelDefault;
class UITabbedPane;
namespace MessageDispatch { class Callback; }

// the seams of the window to the game (Game::getGameInputMap)
namespace SwgCuiControlsHost
{
    struct Services
    {
        // the ground scene's input map; empty = InputScheme::getGroundInputMap()
        std::function<InputMap *()> getGameInputMap;
    };
    Services &services();
    InputMap *getGameInputMap();
}

class SwgCuiControlsMenu : public CuiMediator, public UIEventCallback, public MessageDispatch::Receiver
{
public:
    // the Callback receiver the window hangs on InputScheme's scheme change Callback: performCallback = SwgCuiControlsMenu::onSchemeChanged
    class InputSchemeCallbackReceiver : public CallbackReceiver
    {
    public:
        explicit InputSchemeCallbackReceiver(SwgCuiControlsMenu *owner) : m_owner(owner) {}      // inline allocation of 8 bytes
        virtual void performCallback();
        virtual ~InputSchemeCallbackReceiver() {}
        void clearOwner() { m_owner = nullptr; }
    private:
        SwgCuiControlsMenu *m_owner;                                                              // +4
    };

    explicit SwgCuiControlsMenu(UIPage &page);

    // ---- CuiMediator slot 2 -------------------------------------------------------------------------------------------------------------------------------------
    virtual bool close();                                                 // deactivate, handled

    // UIEventCallback -
    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);
    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnCheckboxSet(UIWidget *context);
    virtual void OnCheckboxUnset(UIWidget *context);
    virtual void OnTabbedPaneChanged(UIWidget *context);
    virtual void OnGenericSelectionChanged(UIWidget *context);

    // MessageDispatch::Receiver -
    virtual void receiveMessage(const MessageDispatch::Emitter &source, const MessageDispatch::MessageBase &message);

    // ---- the window --------------------------------------------------------------------------------------------------------------------------------------------------
    void updateBindList();                                                // the table rows of the selected category (the selection and scroll position are kept)
    bool apply();                                                         // the scratch map into the game's map, the file written, the keybindings signal
    void fillCategoryTabs();
    void fillPresetCombo();
    void updateCheckboxes();
    void onSchemeChanged();
    void resetToDefaults();                                               // the selected scheme's defaults (after the confirmation of InputScheme::resetFromType)
    void onModalChatBoxClosed(const CuiMessageBox &box);
    void onCheckboxChanged(UIWidget *checkbox);

    InputMap *getRebindingMap() const { return m_rebindingMap; }
    InputMap *getInputMap() const { return m_inputMap; }
    UITable *getTableBinds() const { return m_tableBinds; }
    UITableModelDefault *getTableModel() const { return m_tableModel; }
    UIComboBox *getComboPreset() const { return m_comboPreset; }
    UITabbedPane *getTabBinds() const { return m_tabBinds; }
    UIButton *getButtonOk() const { return m_buttonOk; }
    UIButton *getButtonCancel() const { return m_buttonCancel; }
    UIButton *getButtonApply() const { return m_buttonApply; }
    UIButton *getButtonDelete() const { return m_buttonDelete; }
    UIButton *getButtonResetDefaults() const { return m_buttonResetDefaults; }
    UIButton *getButtonRebind() const { return m_buttonRebind; }
    UICheckbox *getCheckMouseMode() const { return m_checkMouseMode; }
    UICheckbox *getCheckModalChat() const { return m_checkModalChat; }
    UICheckbox *getCheckChaseCam() const { return m_checkChaseCam; }
    UICheckbox *getCheckTurnStrafes() const { return m_checkTurnStrafes; }
    UIPage *getEntryPage() const { return m_entryPage; }
    CuiControlsMenuBindEntry *getBindEntry() const { return m_bindEntry; }
    const std::string &getSelectedCategory() const { return m_selectedCategory; }

    static const char *const CategoryAll;                                 // "all"
    static const char *const CategoryCustom;                              // "custom"
    static const char *const CategoryInternal;                            // "internal"

protected:
    virtual ~SwgCuiControlsMenu();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiControlsMenu();
    SwgCuiControlsMenu(const SwgCuiControlsMenu &);
    SwgCuiControlsMenu &operator=(const SwgCuiControlsMenu &);

    UIButton *m_buttonCancel;                                             // +0x94
    UIButton *m_buttonOk;                                                 // +0x98
    UIButton *m_buttonApply;                                              // +0x9c
    UIButton *m_buttonDelete;                                             // +0xa0
    UIButton *m_buttonResetDefaults;                                      // +0xa4
    UIButton *m_buttonRebind;                                             // +0xa8
    UIPage *m_entryPage;                                                  // +0xac
    CuiControlsMenuBindEntry *m_bindEntry;                                // +0xb0
    InputMap *m_rebindingMap;                                             // +0xb4
    InputMap *m_inputMap;                                                 // +0xb8
    UITable *m_tableBinds;                                                // +0xbc
    UITableModelDefault *m_tableModel;                                    // +0xc0
    UIComboBox *m_comboPreset;                                            // +0xc4
    UITabbedPane *m_tabBinds;                                             // +0xc8
    UICheckbox *m_checkMouseMode;                                         // +0xcc
    UICheckbox *m_checkModalChat;                                         // +0xd0
    UICheckbox *m_checkChaseCam;                                          // +0xd4
    UICheckbox *m_checkTurnStrafes;                                       // +0xd8
    InputSchemeCallbackReceiver *m_schemeReceiver;                        // +0xdc
    CuiMessageBox *m_box;                                                 // +0xe0
    MessageDispatch::Callback *m_callback;                                // +0xe4
    std::string m_selectedCategory;                                       // +0xe8
};

#endif
