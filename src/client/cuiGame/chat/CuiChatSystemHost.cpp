// CuiChatSystemHost.cpp -- the defaults of CuiChatSystemHost; see CuiChatSystemHost.h.
#include "CuiChatSystemHost.h"

#include "CachedNetworkId.h"
#include "ClientObject.h"
#include "CommandCppFuncs.h"
#include "CreatureObject.h"
#include "CuiChatManager.h"
#include "CuiManagersHost.h"
#include "CuiSoundManager.h"
#include "GameMessageTypes.h"
#include "ShipObject.h"
#include "StringId.h"
#include "TangibleObject.h"

#include <cstdio>
#include <set>

namespace
{
    CuiChatSystemHost *s_host = nullptr;
}

void CuiChatSystemHost::unimplemented(const char *what)
{
    static std::set<std::string> reported;
    if (reported.insert(what ? what : "").second)
        std::fprintf(stderr, "UNIMPLEMENTED: %s\n", what ? what : "");
}

void CuiChatSystemHost::setHost(CuiChatSystemHost *host) { s_host = host; }

CuiChatSystemHost &CuiChatSystemHost::get()
{
    static CuiChatSystemHost defaultHost;
    return s_host ? *s_host : defaultHost;
}

bool CuiChatSystemHost::getSinglePlayer() { return CuiManagersHost::get().isOfflineMode(); }
float CuiChatSystemHost::getElapsedTime() { return CuiManagersHost::get().getCurrentTimeMs(); }
bool CuiChatSystemHost::hasPlayer() { return CuiManagersHost::get().hasPlayer(); }
NetworkId CuiChatSystemHost::getPlayerNetworkId() { return CuiManagersHost::get().getPlayerNetworkId(); }
void CuiChatSystemHost::sendNetworkMessage(const GameNetworkMessage &message, bool reliable) { CuiManagersHost::get().sendNetworkMessage(message, reliable); }

bool CuiChatSystemHost::constructChatAvatarId(const std::string &name, ChatAvatarId &avatarId) { return CuiChatManager::constructChatAvatarId(name, avatarId); }
Unicode::String CuiChatSystemHost::prosify(const ChatAvatarId &actor, const StringId &stringId) { return CuiChatManager::prosify(actor, stringId); }
Unicode::String CuiChatSystemHost::prosify(const ChatAvatarId &actor, const Unicode::String &otherText, const StringId &stringId) { return CuiChatManager::prosify(actor, otherText, stringId); }

void CuiChatSystemHost::playSound(const std::string &name) { CuiSoundManager::play(name); }
void CuiChatSystemHost::printToChat(const Unicode::String &text) { CommandCppFuncs::services().printToChat(text); }

CuiChatSystemHost::TargetedTellTarget CuiChatSystemHost::getTargetedTellTarget(Unicode::String &localizedName)
{
    CreatureObject *const creature = CommandCppFuncs::services().getPlayerCreature();
    if (!creature)
        return TTT_noPlayerCreature;
    TangibleObject *const target = dynamic_cast<TangibleObject *>(creature->getLookAtTarget().getObject());
    if (!target)
        return TTT_notAPlayer;
    bool isPlayer = target->isPlayerOrAttackerFlagged();
    if (!isPlayer)
    {
        ShipObject *const ship = target->asShipObject();                                                     // virtual slot 29 (+0x74)
        isPlayer = ship != nullptr && ship->isPlayerControlled();
    }
    if (!isPlayer)
        return TTT_notAPlayer;
    localizedName = target->getLocalizedName();
    return TTT_player;
}
