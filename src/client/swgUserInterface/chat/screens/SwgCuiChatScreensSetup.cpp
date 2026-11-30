// SwgCuiChatScreensSetup.cpp -- see SwgCuiChatScreensSetup.h.
#include "SwgCuiChatScreensSetup.h"

#include "CuiChatBubbleManager.h"
#include "CuiConsoleHelper.h"
#include "CuiIoWin.h"
#include "CuiManager.h"
#include "CuiManagersHost.h"
#include "CuiMediatorFactory.h"
#include "CuiMessageBox.h"
#include "CuiPreferences.h"
#include "CuiSettings.h"
#include "CuiSoundManager.h"
#include "CuiSystemMessageManager.h"
#include "InputScheme.h"
#include "SwgCuiChatRooms.h"
#include "SwgCuiChatRoomsHost.h"
#include "SwgCuiChatWindowBindings.h"
#include "SwgCuiCommandParserUI.h"

#include <functional>
#include <vector>

namespace
{
    // the SwgCuiChatRoomsHost whose performAction reaches the manager host (the tree widget stays the logging default)
    class BoundChatRoomsHost : public SwgCuiChatRoomsHost
    {
    public:
        virtual bool performAction(const std::string &action, const Unicode::String &parameter)
        {
            CuiManagersHost::get().performAction(action, parameter);
            return true;
        }
    };
    BoundChatRoomsHost s_boundHost;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiChatScreensSetup::installBindings()
{
    // ---- the "ui" command parser ----------------------------------------------------------------------------------------------------------------------
    SwgCuiCommandParserUI::Host &ui = SwgCuiCommandParserUI::host();
    ui.getDeadZone = [](int &width, int &height)
    {
        if (CuiIoWin *const io = CuiManager::getIoWin())
        {
            width = static_cast<int>(io->getDeadZone().Width());
            height = static_cast<int>(io->getDeadZone().Height());
        }
    };
    ui.setDeadZone = [](int x, int y)
    {
        if (CuiIoWin *const io = CuiManager::getIoWin())
            io->setDeadZone(UISize(x, y));
    };
    ui.getCameraInertia = []() { return CuiPreferences::getCameraInertia(); };
    ui.setCameraInertia = [](float f) { CuiManager::setCameraInertia(f); };
    ui.getPointerModeMouseCamera = []() { return CuiPreferences::getPointerModeMouseCameraEnabled(); };
    ui.setPointerModeMouseCamera = [](bool b) { CuiPreferences::setPointerModeMouseCameraEnabled(b); };
    ui.performAction = [](const std::string &action, const Unicode::String &parameter)
    {
        CuiManagersHost::get().performAction(action, parameter);
        return true;
    };
    ui.resetHudSettings = []() { CuiSettings::resetForPlayer(); };
    ui.getPaletteNames = []() { return std::vector<std::string>(CuiPreferences::getPaletteNames(true)); };
    ui.setPaletteName = [](const std::string &name) { return CuiPreferences::setPaletteName(name, true); };
    ui.getInputSchemes = []()
    {
        std::vector<std::string> names;
        InputScheme::getSchemeNames(names);
        return names;
    };
    ui.resetInputScheme = [](const std::string &name) { return InputScheme::resetFromType(name, true); };
    ui.setReticleSelect = [](int i) { CuiPreferences::setReticleSelect(i); };
    ui.setRadarSelect = [](int i) { CuiPreferences::setRadarSelect(i); };
    ui.createMessageBox = [](bool modal) { CuiMessageBox::createMessageBox(nullptr, modal, false, true); };
    ui.getBubblesDurationScale = []() { return CuiChatBubbleManager::getBubblesDurationScale(); };
    ui.getBubblesDurationMin = []() { return CuiChatBubbleManager::getBubblesDurationMin(); };
    ui.getBubblesDurationMax = []() { return CuiChatBubbleManager::getBubblesDurationMax(); };
    ui.setBubblesDurationScale = [](float f) { CuiChatBubbleManager::setBubblesDurationScale(f); };
    ui.setBubblesDurationMin = [](float f) { CuiChatBubbleManager::setBubblesDurationMin(f); };
    ui.setBubblesDurationMax = [](float f) { CuiChatBubbleManager::setBubblesDurationMax(f); };
    ui.setBubblesEnabled = [](bool b) { CuiChatBubbleManager::setBubblesEnabled(b); };
    ui.setBubblesMinimized = [](bool b) { CuiChatBubbleManager::setBubblesMinimized(b); };

    // ---- the console helper -----------------------------------------------------------------------------------------------------------------------------
    CuiConsoleHelper::Host &console = CuiConsoleHelper::host();
    console.sendFakeSystemMessage = [](const Unicode::String &text) { CuiSystemMessageManager::sendFakeSystemMessage(text, false); };
    console.playSound = [](const std::string &name) { CuiSoundManager::play(name); };

    // ---- the chat room windows ---------------------------------------------------------------------------------------------------------------------------
    SwgCuiChatRoomsHost::set(&s_boundHost);

    // ---- the chat window's message callbacks and seams (SwgCuiChatWindowBindings) --------------------------------------------------------------
    SwgCuiChatWindowBindings::install();
}

void SwgCuiChatScreensSetup::installMediators()
{
    // "WS_ChatRooms" -> "/pda.ChatRooms", duplicateOnly = true (Constructor<SwgCuiChatRooms>, vtable)
    if (!CuiMediatorFactory::findConstructor(SwgCuiChatRooms::MediatorName))
        CuiMediatorFactory::addConstructor(SwgCuiChatRooms::MediatorName, new CuiMediatorFactory::Constructor<SwgCuiChatRooms>(SwgCuiChatRooms::PagePath, true));

    installBindings();
    installParserHooks();                                   // sub parsers + Game::gameOptionChanged
}

void SwgCuiChatScreensSetup::resetForTests()
{
    SwgCuiChatWindowBindings::remove();
    SwgCuiChatRoomsHost::set(nullptr);
}
