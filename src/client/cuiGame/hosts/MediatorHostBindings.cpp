// MediatorHostBindings.cpp -- the CuiMediatorHost::Services hooks the screens' common base class (CuiMediator) reaches into other
// packages for.  Everything forwards to a real function.
//
//   reportObjectOutOfRange  CuiMediator::update: a window whose associated object (a vendor, a container, a crafting station ...) was lost or is
//                            out of range tells the player ("ui:sui_obj_lost" without an object, "ui:sui_out_of_range_prose" with the object's name as the target: CuiStringVariablesManager,
//                            ClientObject::getLocalizedName) through CuiSystemMessageManager::sendFakeSystemMessage(text, false), then closes the window
//   textboxSelectAllAtEnd  CuiMediator::activate: a focused text box (dynamic_cast to UITextbox, RTTI) gets its vtable slot 0xe4 (SelectAll)
//   checkboxSetChecked  CuiMediator (popup help) / the constructor: UICheckbox::SetChecked on the window's popup help checkbox
//   popContextWidgetsFor  CuiMediator::deactivate: UIManager::FindAssociatedPopupMenu(page) -- the first child of the context page (UIManager +0xd8) that is a
//                            popup menu (type id 0x1a) whose owning page (+0x130) is the page -- is popped with UIManager::PopContextWidgets(menu)
//   CuiWorkspace::Hooks releaseMouseLock  CuiWorkspace::focusMediator: UIPage::ReleaseMouseLock(workspace page = the zero point) before the mediator
//                            takes the focus (a widget that holds the mouse lock inside the old window lets go of it)
//   ClientMacroManager::Host  the player's macros: the profile path (Game::getPlayerPath), the game input map (Game::getGameInputMap = the held ground
//                            input map of InputScheme) and CuiMessageQueueManager::executeCommandByString.  Without the host the macros were never loaded or saved and
//                            executing one dereferenced a null host.  (InputScheme::fetchGroundInputMap calls ClientMacroManager::load through CommandSetup's loadMacros hook.)
//   SwgCuiServiceHost  the holocron / service windows' performAction (CuiActionManager::performAction: "holocronClosed", "bugReport", "service" ...) and executeCommandByString
//                            (the holocron's command buttons)
//   SwgCuiToolbarHost showCommandAcquiredMessage  SwgCuiToolbar::onCommandAdded: the system message "ui_skl:command_acquired_prose" with the localized name of the
//                            new command (CuiSkillManager::localizeCmdName of the lower cased name, Unicode::toLower) as the first variable, then CuiSystemMessageManager::sendFakeSystemMessage(text, false)
#include "ScreenHostsInternal.h"

#include "ClientMacroManager.h"
#include "CommandCppFuncs.h"
#include "ClientObject.h"
#include "CuiActionManager.h"
#include "CuiMediatorHost.h"
#include "CuiMessageQueueManager.h"
#include "CuiSkillManager.h"
#include "CuiStringIdsSkill.h"
#include "CuiStringVariablesManager.h"
#include "CuiSystemMessageManager.h"
#include "CuiWorkspace.h"
#include "Game.h"
#include "InputScheme.h"
#include "ServiceHost.h"
#include "StringId.h"
#include "SwgCuiToolbarHost.h"
#include "SwgCuiChatWindowTypes.h"
#include "UICheckbox.h"
#include "UIMenuContext.h"
#include "UIPage.h"
#include "UIPopupMenu.h"
#include "UITextbox.h"
#include "UnicodeUtils.h"

namespace
{
    void reportObjectOutOfRange(Object *object)
    {
        Unicode::String text;
        const ClientObject *const clientObject = object ? object->asClientObject() : nullptr;
        if (!clientObject)
            text = StringId("ui", "sui_obj_lost").localize();
        else
        {
            const Unicode::String empty;
            CuiStringVariablesManager::process(StringId("ui", "sui_out_of_range_prose"), empty, clientObject->getLocalizedName(), empty, text);
        }
        CuiSystemMessageManager::sendFakeSystemMessage(text, false);
    }

    void textboxSelectAllAtEnd(UIWidget &widget)
    {
        if (UITextbox *const textbox = dynamic_cast<UITextbox *>(&widget))
        {
            textbox->SelectAll();                                                                              // vtable +0xe4
            textbox->MoveCaratToEndOfLine();
        }
    }

    class ProductionMacroHost : public ClientMacroManager::Host
    {
    public:
        bool getPlayerPath(std::string &loginId, std::string &clusterName, Unicode::String &playerName, NetworkId &id) override { return Game::getPlayerPath(loginId, clusterName, playerName, id); }
        InputMap *getGameInputMap() override { return Game::getGameInputMap(); }
        bool executeCommandByString(const std::string &commands, bool echo) override { return CuiMessageQueueManager::executeCommandByString(commands, echo); }
    };
    ProductionMacroHost s_macroHost;

    // SwgCuiServiceHost (the holocron, the service / ticket submission / harassment windows): the two members whose defaults only logged UNIMPLEMENTED.  The others forward to the
    // customer service manager's host (CuiServiceBindings) or call the reconstructed function directly.
    class ProductionServiceHost : public SwgCuiServiceHost
    {
    public:
        void performAction(const std::string &action, const Unicode::String &params) override { CuiActionManager::performAction(action, params); }
        bool executeCommandByString(const std::string &command, bool convertPlus) override { return CuiMessageQueueManager::executeCommandByString(command, convertPlus); }
    };
    ProductionServiceHost s_serviceHost;

    void showCommandAcquiredMessage(const std::string &commandName)
    {
        Unicode::String localized;
        CuiSkillManager::localizeCmdName(Unicode::toLower(commandName), localized);
        const Unicode::String empty;
        Unicode::String text;
        CuiStringVariablesManager::process(CuiStringIdsSkill::command_acquired_prose(), localized, empty, empty, text);
        CuiSystemMessageManager::sendFakeSystemMessage(text, false);
    }

    void popContextWidgetsFor(UIPage &page)
    {
        UIPage *const contextPage = UIMenuContext::GetContextPage();                                           // UIManager +0xd8
        if (!contextPage)
            return;
        UIBaseObject::UIObjectList children;
        contextPage->GetChildren(children);                                                                    // vtable +0x50
        // walks the child list backwards (a reverse iterator: node = head; node != first; node = node->prev, the element of node->prev).  The newest
        // context widget is the first child (PushContextWidget moves it to the top), so the OLDEST menu of the page is found, and PopContextWidgets pops it together with
        // every widget pushed after it (its sub menus)
        for (UIBaseObject::UIObjectList::const_reverse_iterator i = children.rbegin(); i != children.rend(); ++i)
        {
            UIPopupMenu *const menu = dynamic_cast<UIPopupMenu *>(*i);                                         // IsA(0x1a)
            if (menu && menu->GetOwningPage() == &page)
            {
                UIMenuContext::PopContextWidgets(menu);
                return;
            }
        }
    }
}

void ScreenHostsInternal::installMediatorHostBindings()
{
    // Game's chat output: the lines the chat log, the command functions, the customer service and the login date line print reach the chat windows
    CommandCppFuncs::services().printToChat = &SwgCuiChatWindow::printPrelocalizedChat;
    ClientMacroManager::setHost(&s_macroHost);
    SwgCuiServiceHost::setHost(&s_serviceHost);
    SwgCuiToolbarHost::Services &toolbar = SwgCuiToolbarHost::services();
    if (!toolbar.showCommandAcquiredMessage)
        toolbar.showCommandAcquiredMessage = &showCommandAcquiredMessage;
    if (!CuiWorkspace::hooks().releaseMouseLock)
        CuiWorkspace::hooks().releaseMouseLock = [](UIPage &page) { page.ReleaseMouseLock(UIPoint(0, 0)); };
    CuiMediatorHost::Services &s = CuiMediatorHost::services();
    if (!s.reportObjectOutOfRange)
        s.reportObjectOutOfRange = &reportObjectOutOfRange;
    if (!s.textboxSelectAllAtEnd)
        s.textboxSelectAllAtEnd = &textboxSelectAllAtEnd;
    if (!s.popContextWidgetsFor)
        s.popContextWidgetsFor = &popContextWidgetsFor;
    if (!s.checkboxSetChecked)                                                                                  // CuiMediator .. : the popup help checkbox, UICheckbox::SetChecked
        s.checkboxSetChecked = [](UIWidget &widget, bool checked, bool sendCallback) { if (UICheckbox *const checkbox = dynamic_cast<UICheckbox *>(&widget)) checkbox->SetChecked(checked, sendCallback); };
}

void ScreenHostsInternal::removeMediatorHostBindings()
{
    ClientMacroManager::setHost(nullptr);
    SwgCuiServiceHost::setHost(nullptr);
    SwgCuiToolbarHost::services().showCommandAcquiredMessage = nullptr;
    CuiWorkspace::hooks().releaseMouseLock = nullptr;
    CuiMediatorHost::Services &s = CuiMediatorHost::services();
    s.reportObjectOutOfRange = nullptr;
    s.textboxSelectAllAtEnd = nullptr;
    s.popContextWidgetsFor = nullptr;
    s.checkboxSetChecked = nullptr;
}
