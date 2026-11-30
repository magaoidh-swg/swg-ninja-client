// CommandHandlerBindings.cpp -- binds the client command functions of CommandHandlers.h (open, examine, pickup, equip, drop, activate,
// conversation, map locations, friends, language, the CSR commands ...) to the command table under their original addresses (CommandCppFuncs::setHandler), gives them the
// ClientGame administrator switch of the loaded configuration (ConfigClientGame: [ClientGame] 0fd345d9) and connects the group invitation handler
// GroupInviteManager, CreatureObject::groupInviterChanged -> GroupManager.  Installed by ClientScreenHosts::installAll beside the host list.
#include "ScreenHostsInternal.h"

#include "CommandHandlers.h"
#include "ConfigClientGame.h"
#include "CuiChatHost.h"
#include "GroupInviteManager.h"
#include "SwgCuiCommunityHost.h"

namespace
{
    bool s_installed = false;

    // [ClientGame] 0fd345d9 (an opaque hash name, default off), read once by ConfigClientGame::install (one reader for the
    // command functions, the inventory host and the "commands" parser)
    bool isAdminEnabledFromConfig() { return ConfigClientGame::getAdminEnabled(); }

    // the player's languages: the skill mods "<language>_speak" / "<language>_comprehend" of the player creature (ChatScreenHost: PlayerObject), the spoken
    // language variable and the "setSpokenLanguage" command of SwgCuiCommunityHost
    bool playerSpeaksLanguage(int languageId) { return CuiChatHost::get().playerSpeaksLanguage(static_cast<uint32_t>(languageId)); }
    bool playerComprehendsLanguage(int languageId) { return CuiChatHost::get().playerComprehendsLanguage(static_cast<uint32_t>(languageId)); }
    int getPlayerSpokenLanguage() { return SwgCuiCommunityHost::get().getPlayerSpokenLanguage(); }
    void setPlayerSpokenLanguage(int languageId) { SwgCuiCommunityHost::get().setPlayerSpokenLanguage(languageId); }
}

void ScreenHostsInternal::installCommandHandlers()
{
    CommandHandlers::Services &services = CommandHandlers::services();
    services.isAdminEnabled = &isAdminEnabledFromConfig;
    services.playerSpeaksLanguage = &playerSpeaksLanguage;
    services.playerComprehendsLanguage = &playerComprehendsLanguage;
    services.getPlayerSpokenLanguage = &getPlayerSpokenLanguage;
    services.setPlayerSpokenLanguage = &setPlayerSpokenLanguage;
    CommandHandlers::install();
    GroupInviteManager::install();
    s_installed = true;
}

void ScreenHostsInternal::removeCommandHandlers()
{
    GroupInviteManager::remove();
    CommandHandlers::remove();
    CommandHandlers::resetServices();
    s_installed = false;
}

bool ScreenHostsInternal::isCommandHandlersInstalled() { return s_installed && CommandHandlers::isInstalled() && GroupInviteManager::isInstalled(); }
