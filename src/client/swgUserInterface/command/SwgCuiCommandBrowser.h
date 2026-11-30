// SwgCuiCommandBrowser.h -- the command browser ("/skill.commandbrowser", factory name "WS_CommandBrowser"): tabs of draggable command icons (combat abilities, socials,
// moods, space / astromech abilities, chatter phrases, other abilities and the player's macros) with the name and description of the selected one, and the New / Edit /
// Delete macro buttons.  A double click executes the command; dragging an icon onto the toolbar puts it there.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_COMMAND_SWGCUICOMMANDBROWSER_H
#define SWG_CLIENT_SWGUSERINTERFACE_COMMAND_SWGCUICOMMANDBROWSER_H

#include "CuiMediator.h"
#include "UIEventCallback.h"
#include "Unicode.h"

#include <cstdint>
#include <string>
#include <utility>

class CuiDragInfo;
class PlayerObject;
class UIButton;
class UIImageStyle;
class UIPage;
class UITabbedPane;
class UIText;
class UIVolumePage;
class UIWidget;
struct UIColor;
namespace MessageDispatch { class Callback; }

// the PlayerObject::Messages of the original (CommandAdded / CommandRemoved / CommandsChanged; their emitters are the change callbacks of PlayerObject's command list).
// PlayerObject sits below the user interface, so the tags live here and PlayerObject::hooks() emits them (bound by GroundHudBindings::bindPlayerObjectCallbacks).
namespace SwgCuiCommandBrowserMessages
{
    struct CommandAdded    { typedef std::pair<const PlayerObject *, std::string> Payload; };
    struct CommandRemoved  { typedef std::pair<PlayerObject *, std::string> Payload; };
    struct CommandsChanged { typedef PlayerObject Payload; };
}

class SwgCuiCommandBrowser : public CuiMediator, public UIEventCallback
{
public:
    enum Category
    {
        C_None = 0,
        C_Combat = 1,
        C_Social = 2,
        C_Mood = 3,
        C_Space = 4,
        C_Astromech = 5,
        C_Chatter = 6,
        C_Macro = 7,
        C_Other = 8
    };

    explicit SwgCuiCommandBrowser(UIPage &page);

    // UIEventCallback -
    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);      // slot 0: a double click on an icon executes its command
    virtual void OnButtonPressed(UIWidget *context);                      // slot 11: New / Edit / Delete macro
    virtual void OnTabbedPaneChanged(UIWidget *context);
    virtual void OnVolumePageSelectionChanged(UIWidget *context);

    // ---- selecting from outside (the toolbar / chat window actions "commandBrowserString" / "commandBrowserMacro") ----------------------------------------------------
    void selectCommandString(const std::string &text);                    // a typed command line (the input map's text for a CMD_ name is used when there is one)
    void selectCommand(const std::string &commandLine);                   // the tab of the command, then its icon is selected
    void selectMacro(const std::string &macroName);                       // the macro tab, then the macro's icon

    // ---- the lists --------------------------------------------------------------------------------------------------------------------------------------------------------
    void rebuildList();                                                   // the icons of the active tab
    void updateDescription();                                             // name and description of the selected icon, the edit / delete buttons
    int getCategory() const { return m_category; }
    // the category of a tab data name ("@ui_command:command_tab_combat" ...), 0 for an unknown name
    static int categoryOfTabName(const std::string &tabName);
    static const char *getTabName(int category);                          // the statics (null for an invalid category)
    // whether the command line of an icon belongs to the active tab
    bool commandIsShown(const std::string &commandLine) const;

    // ---- the macro messages (ClientMacroManager::Messages::Added / Removed / Modified) and the command messages ------------------------------------------------------
    void onCommandsChanged(const PlayerObject &) {}                       // the original does nothing
    void onCommandAdded(const SwgCuiCommandBrowserMessages::CommandAdded::Payload &payload);
    void onCommandRemoved(const SwgCuiCommandBrowserMessages::CommandRemoved::Payload &payload);
    void onMacroAdded(const std::string &macroName);
    void onMacroRemoved(const std::string &macroName);
    void onMacroModified(const std::string &macroName);

    UIVolumePage *getVolume() const { return m_volume; }
    UIVolumePage *getMacroVolume() const { return m_macroVolume; }
    UITabbedPane *getTabs() const { return m_tabs; }
    UIText *getTextName() const { return m_textName; }
    UIText *getTextDesc() const { return m_textDesc; }
    UIPage *getSample() const { return m_sample; }
    UIPage *getInfo() const { return m_info; }
    UIButton *getButtonNewMacro() const { return m_buttonNewMacro; }
    UIButton *getButtonEditMacro() const { return m_buttonEditMacro; }
    UIButton *getButtonDeleteMacro() const { return m_buttonDeleteMacro; }
    uint32_t getShipCrc() const { return m_shipCrc; }

    // the drag info of an icon cell: the "icon" child of the cell; false when the cell has none
    static bool getDragInfo(UIBaseObject &cell, CuiDragInfo &info);

    static const char *const IconChildName;                               // "icon"
    static const char *const LowerDisplayNameProperty;                    // "LowerDisplayName"
    static const char *const NewMacroAction;                              // "newMacro"

protected:
    virtual ~SwgCuiCommandBrowser();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiCommandBrowser();
    SwgCuiCommandBrowser(const SwgCuiCommandBrowser &);
    SwgCuiCommandBrowser &operator=(const SwgCuiCommandBrowser &);

    void hideCells(UIPage &page);                                         // the icons are hidden and disabled, not deleted (they are reused)
    void addSocialIcon(const std::string &name, uint32_t socialId);
    void addChatterIcon(const std::string &commandLine);
    void addMoodIcon(const std::string &name, const Unicode::String &displayName);
    void addMacroIcon(const std::string &macroName, const std::string &userDefinedName, const std::string &commandString, const std::string &icon, UIWidget *insertBefore);
    void addCommandIcon(const std::string &name, UIWidget *insertBefore);
    UIWidget *findAndSelectCell(const std::string &name, UIPage &volume);
    UIWidget *placeIcon(const std::string &name, CuiDragInfo &info, UIWidget *insertBefore, UIPage &volume, UIImageStyle *style);
    UIWidget *createCell(const std::string &name, CuiDragInfo &info, UIWidget *hiddenCell, UIPage &volume, UIWidget *&reusable, UIImageStyle *style);
    static UIWidget *findInsertCell(UIPage &volume, const Unicode::String &displayName, bool &exists);
    void removeCell(const std::string &name, UIPage &volume);

    MessageDispatch::Callback *m_callback;                                // +0x88
    UIButton *m_buttonNewMacro;                                           // +0x8c
    UIButton *m_buttonEditMacro;                                          // +0x90
    UIButton *m_buttonDeleteMacro;                                        // +0x94
    UIVolumePage *m_volume;                                               // +0x98
    UIVolumePage *m_macroVolume;                                          // +0x9c
    UITabbedPane *m_tabs;                                                 // +0xa0
    UIText *m_textName;                                                   // +0xa4
    UIText *m_textDesc;                                                   // +0xa8
    UIPage *m_sample;                                                     // +0xac
    UIPage *m_info;                                                       // +0xb0
    int m_category;                                                       // +0xb4
    uint32_t m_shipCrc;                                                   // +0xb8
};

#endif
