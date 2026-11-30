// SwgCuiGameMenu.h -- the game menu (Esc): Resume, Log out (back to the character / scene selection), Exit, and the hidden Locations / Credits buttons.
//
// Original layout (sizeof 0x9c): CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 buttonResume ("ResumeButton") | +0x8c buttonDisconnect ("DisconnectButton") |
//   +0x90 buttonExit ("ExitButton") | +0x94 buttonLocations ("locationsButton", hidden) | +0x98 buttonCredits ("buttonCredits").
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CORE_SWGCUIGAMEMENU_H
#define SWG_CLIENT_SWGUSERINTERFACE_CORE_SWGCUIGAMEMENU_H

#include "CuiMediator.h"
#include "UIEventCallback.h"

class UIButton;
class UIPage;
class UIWidget;

class SwgCuiGameMenu : public CuiMediator, public UIEventCallback
{
public:
    static const char *const MediatorName;      // "GameMenu"
    static const char *const PagePath;          // "/GameMenu"

    // what a button press does (SwgCuiGameMenu::OnButtonPressed maps the widget to one of these)
    enum Action
    {
        A_none,
        A_resume,            // ResumeButton: close the menu (close() puts the HUD back)
        A_exit,              // ExitButton: Game::setDone, unless the install argument is 1
        A_disconnect,        // DisconnectButton: leave the scene (cluster disconnect + scene cleanup), Backdrop + AvatarSelection / SceneSelection
        A_credits,           // buttonCredits: the Credits screen
        A_locations          // locationsButton: the Locations screen
    };

    explicit SwgCuiGameMenu(UIPage &page);

    virtual bool close();
    virtual void OnButtonPressed(UIWidget *context);

    // the widget -> action mapping of OnButtonPressed (A_none for any other widget)
    Action getActionFor(const UIWidget *context) const;

    UIButton *getButtonResume() const { return m_buttonResume; }
    UIButton *getButtonDisconnect() const { return m_buttonDisconnect; }
    UIButton *getButtonExit() const { return m_buttonExit; }
    UIButton *getButtonLocations() const { return m_buttonLocations; }
    UIButton *getButtonCredits() const { return m_buttonCredits; }

protected:
    virtual ~SwgCuiGameMenu();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiGameMenu();
    SwgCuiGameMenu(const SwgCuiGameMenu &);
    SwgCuiGameMenu &operator=(const SwgCuiGameMenu &);

    UIButton *m_buttonResume;                                    // +0x88
    UIButton *m_buttonDisconnect;                                // +0x8c
    UIButton *m_buttonExit;                                      // +0x90
    UIButton *m_buttonLocations;                                 // +0x94
    UIButton *m_buttonCredits;                                   // +0x98
};

#endif
