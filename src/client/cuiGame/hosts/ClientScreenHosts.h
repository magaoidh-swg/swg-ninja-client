// ClientScreenHosts.h -- the production hosts the client application installs for the game screens.
//
// The screen libraries (inventory, chat, overlays, datapad, social, dialogs, trade, crafting, mission, character, community, alarm ...) reach the live client through small Host
// interfaces whose defaults answer like a client with no game world and log "UNIMPLEMENTED" once.  installAll() replaces those defaults by hosts backed by the reconstructed
// Game, the object classes and the managers (CuiPreferences / CuiSettings, CuiChatBubbleManager, CuiSocialsManager, CuiSystemMessageManager, ClientCommandQueue ...).  A seam
// whose original function is not reconstructed keeps the library default (the production host forwards it) so that it still logs instead of failing silently.
//
// Order: call after the managers install (CuiRuntime::install) and, for the chat host, BEFORE CuiChatRoomBindings::installChatHostBinding (that binding wraps whichever
// CuiChatHost is current).  Everything is idempotent.
#ifndef SWG_CLIENT_CUIGAME_HOSTS_CLIENTSCREENHOSTS_H
#define SWG_CLIENT_CUIGAME_HOSTS_CLIENTSCREENHOSTS_H

#include <string>
#include <vector>

class ConfigFile;

namespace ClientScreenHosts
{
    // `config` is the client configuration (swgemu.cfg and its includes); it feeds the few config driven values the hosts answer ([ClientGame] 0fd345d9, the
    // [ClientUserInterface] chat bubble keys; profanityFiltered is Game's).  May be null (the originals' defaults).  Not owned; must outlive the hosts.
    void installAll(const ConfigFile *config);
    void removeAll();
    bool isInstalled();

    // the hosts that must replace what the game install (Game::install / CuiCombatBindings::install) bound: the prose variable host.  Call after CuiCombatBindings::install().
    void installAfterGame();

    // once per frame: AlarmManager::alter (the original calls it from GroundScene::alter)
    void update(float elapsedSeconds);

    // the names of the hosts this call installed (diagnostics / tests), in install order
    std::vector<std::string> getInstalledHostNames();
    // the names of the screen hosts that are still the library defaults (the "host-is-default probe"); empty when every screen host is production
    std::vector<std::string> getDefaultHostNames();
}

#endif
