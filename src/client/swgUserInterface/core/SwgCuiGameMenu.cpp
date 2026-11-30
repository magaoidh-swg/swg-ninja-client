// SwgCuiGameMenu.cpp -- see SwgCuiGameMenu.h.
#include "SwgCuiGameMenu.h"

#include "CuiLoginManager.h"
#include "CuiMediatorFactory.h"
#include "SwgCuiCoreHost.h"
#include "SwgCuiHudFactory.h"
#include "SwgCuiLoginHost.h"
#include "SwgCuiLoginSetup.h"
#include "UIButton.h"
#include "UIPage.h"

const char *const SwgCuiGameMenu::MediatorName = "GameMenu";          // the name of the registration
const char *const SwgCuiGameMenu::PagePath = "/GameMenu";

SwgCuiGameMenu::SwgCuiGameMenu(UIPage &page)
: CuiMediator("SwgCuiGameMenu", page),                                // this, "SwgCuiGameMenu", page
  UIEventCallback(),
  m_buttonResume(nullptr),
  m_buttonDisconnect(nullptr),
  m_buttonExit(nullptr),
  m_buttonLocations(nullptr),
  m_buttonCredits(nullptr)
{
    getCodeDataObject(TUIButton, m_buttonResume, "ResumeButton", false);
    getCodeDataObject(TUIButton, m_buttonDisconnect, "DisconnectButton", false);    // the type check, FATAL "Unable to find CodeData object" otherwise
    getCodeDataObject(TUIButton, m_buttonExit, "ExitButton", false);
    getCodeDataObject(TUIButton, m_buttonLocations, "locationsButton", false);
    getCodeDataObject(TUIButton, m_buttonCredits, "buttonCredits", false);

    registerMediatorObject(*m_buttonResume, true);                                  // resume, exit, credits, disconnect; the locations button is not registered
    registerMediatorObject(*m_buttonExit, true);
    registerMediatorObject(*m_buttonCredits, true);
    registerMediatorObject(*m_buttonDisconnect, true);
    m_buttonLocations->SetVisible(false);                                           // vtable +0xb4
}

SwgCuiGameMenu::~SwgCuiGameMenu()
{
    m_buttonResume = nullptr;
    m_buttonDisconnect = nullptr;
    m_buttonExit = nullptr;
    m_buttonLocations = nullptr;
    m_buttonCredits = nullptr;
}

void SwgCuiGameMenu::performActivate()
{
    setPointerInputActive(true);
    setInputToggleActive(false);
    if (SwgCuiLoginHost::services().getGameMode && SwgCuiLoginHost::services().getGameMode() == 1)
        m_buttonExit->SetEnabled(false);
}

void SwgCuiGameMenu::performDeactivate()
{
    setPointerInputActive(false);
    setInputToggleActive(true);
    UIEventCallback *const callback = static_cast<UIEventCallback *>(this);
    m_buttonResume->RemoveCallback(callback);                         // resume, disconnect, exit, locations
    m_buttonDisconnect->RemoveCallback(callback);
    m_buttonExit->RemoveCallback(callback);
    m_buttonLocations->RemoveCallback(callback);
}

bool SwgCuiGameMenu::close()
{
    SwgCuiHudFactory::setHudActive(true);                             // the menu was opened over the HUD
    deactivate();
    return true;
}

SwgCuiGameMenu::Action SwgCuiGameMenu::getActionFor(const UIWidget *context) const
{
    if (!context)
        return A_none;
    if (context == m_buttonResume)
        return A_resume;
    if (context == m_buttonExit)
        return A_exit;
    if (context == m_buttonDisconnect)
        return A_disconnect;
    if (context == m_buttonCredits)
        return A_credits;
    if (context == m_buttonLocations)
        return A_locations;
    return A_none;
}

void SwgCuiGameMenu::OnButtonPressed(UIWidget *context)
{
    const char *next = nullptr;
    switch (getActionFor(context))
    {
    case A_resume:
        close();                                                      // vtable +8 of the mediator
        return;

    case A_exit:
    {
        const SwgCuiLoginHost::Services &login = SwgCuiLoginHost::services();
        const int mode = login.getGameMode ? login.getGameMode() : 0;
        if (mode != 1)
        {
            if (SwgCuiCoreHost::services().setDone)
                SwgCuiCoreHost::services().setDone();
            else
                SwgCuiCoreHost::reportUnimplemented("SwgCuiGameMenu::OnButtonPressed: Game::setDone (hook not installed)");
        }
        return;
    }

    case A_disconnect:
    {
        const SwgCuiLoginHost::Services &login = SwgCuiLoginHost::services();
        if (login.hasScene && login.hasScene())
        {
            CuiLoginManager::disconnectFromCluster();
            SwgCuiCoreHost::call(SwgCuiCoreHost::services().cleanupScene, "SwgCuiGameMenu::OnButtonPressed: Game::cleanupScene (hook not installed)");
        }
        CuiMediatorFactory::activate("Backdrop", nullptr, true);
        if (!(login.getSinglePlayer && login.getSinglePlayer()))
        {
            if (login.disconnectConnectionServer)
                login.disconnectConnectionServer();
            next = SwgCuiLoginSetup::MediatorNames::AvatarSelection;
        }
        else
            next = SwgCuiLoginSetup::MediatorNames::SceneSelection;
        break;
    }

    case A_credits:
        next = "Credits";
        break;

    case A_locations:
        next = "Locations";
        break;

    case A_none:
    default:
        return;
    }
    CuiMediatorFactory::activate(next, nullptr, true);
    deactivate();
}
