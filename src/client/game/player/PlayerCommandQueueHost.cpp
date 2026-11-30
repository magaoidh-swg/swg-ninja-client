// PlayerCommandQueueHost.cpp -- see PlayerCommandQueueHost.h.
#include "PlayerCommandQueueHost.h"

#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientWorld.h"
#include "CommandCppFuncs.h"
#include "CreatureObject.h"
#include "ObjectExternals.h"
#include "PlayerCreatureController.h"
#include "StringId.h"

namespace
{
    using ObjectExternals::unimplemented;

    void defaultSendSystemMessage(const Unicode::String &)
    {
        unimplemented("PlayerCommandQueueHost: CuiSystemMessageManager::sendFakeSystemMessage: the system message is not shown");
    }
    Unicode::String defaultLocalizeProse(const StringId &id, const Unicode::String &, const Unicode::String &, const Unicode::String &)
    {
        unimplemented("PlayerCommandQueueHost: prose package formatting: the tokens %TU / %TT / %TO are not substituted");
        return id.localize();
    }
    Unicode::String defaultLocalizeProseTargetStringId(const StringId &id, const StringId &)
    {
        unimplemented("PlayerCommandQueueHost: prose package formatting with a StringId target: the token is not substituted");
        return id.localize();
    }
    Unicode::String defaultLocomotionText(int)
    {
        unimplemented("PlayerCommandQueueHost: locomotion name: empty text");
        return Unicode::String();
    }
    Unicode::String defaultStateText(int)
    {
        unimplemented("PlayerCommandQueueHost: state name: empty text");
        return Unicode::String();
    }

    Unicode::String defaultLocalize(const StringId &id) { return id.localize(); }
    bool defaultTryLocalize(const StringId &id, Unicode::String &result) { return id.localize(result); }

    PlayerCommandQueueHost::UiHooks makeDefaults()
    {
        PlayerCommandQueueHost::UiHooks h;
        h.sendSystemMessage = &defaultSendSystemMessage;
        h.localizeProse = &defaultLocalizeProse;
        h.localizeProseTargetStringId = &defaultLocalizeProseTargetStringId;
        h.getLocomotionText = &defaultLocomotionText;
        h.getStateText = &defaultStateText;
        h.localize = &defaultLocalize;
        h.tryLocalize = &defaultTryLocalize;
        return h;
    }
    PlayerCommandQueueHost::UiHooks &uiStorage()
    {
        static PlayerCommandQueueHost::UiHooks s_hooks = makeDefaults();
        return s_hooks;
    }
}

PlayerCommandQueueHost::UiHooks &PlayerCommandQueueHost::uiHooks() { return uiStorage(); }
void PlayerCommandQueueHost::resetUiHooks() { uiStorage() = makeDefaults(); }

CreatureObject *PlayerCommandQueueHost::getPlayerCreature() { return CommandCppFuncs::services().getPlayerCreature(); }

PlayerCreatureController *PlayerCommandQueueHost::getPlayerController()
{
    CreatureObject *const creature = getPlayerCreature();
    return creature ? dynamic_cast<PlayerCreatureController *>(creature->getController()) : 0;
}

void PlayerCommandQueueHost::install()
{
    static PlayerCommandQueueHost s_host;
    ClientCommandQueue::setHost(&s_host);
}

bool PlayerCommandQueueHost::hasPlayer() const { return ClientObjectExternals::hooks().getPlayer() != 0; }   // Game::getPlayer
bool PlayerCommandQueueHost::hasPlayerCreature() const { return getPlayerCreature() != 0; }

NetworkId PlayerCommandQueueHost::getPlayerNetworkId() const
{
    Object *const player = ClientObjectExternals::hooks().getPlayer();
    return player ? player->getNetworkId() : NetworkId();
}

NetworkId PlayerCommandQueueHost::getPlayerIntendedTarget() const
{
    CreatureObject *const creature = getPlayerCreature();
    return creature ? creature->getLookAtTarget().getNetworkId() : NetworkId();   // the cached id at +0x598
}

// the object of that name around the player, unlimited range
NetworkId PlayerCommandQueueHost::findObjectByName(const Unicode::String &name) const
{
    Object *const player = ClientObjectExternals::hooks().getPlayer();
    if (!player)
        return NetworkId();
    Object *const found = ClientWorld::findObjectByLocalizedAbbrev(player->getPosition_w(), name, -1.0f, false);
    return found ? found->getNetworkId() : NetworkId();
}

bool PlayerCommandQueueHost::isTestIoWinMode() const { return ClientObjectExternals::hooks().getSinglePlayer(); }

void PlayerCommandQueueHost::sendCommandToServer(uint32_t sequenceId, uint32_t commandHash, const NetworkId &target, const Unicode::String &params)
{
    if (PlayerCreatureController *const controller = getPlayerController())
        controller->sendCommandQueueEnqueue(sequenceId, commandHash, target, params);
    else
        unimplemented("PlayerCommandQueueHost::sendCommandToServer: the player creature has no PlayerCreatureController: the command is not sent");
}

void PlayerCommandQueueHost::sendRemoveToServer(uint32_t sequenceId)
{
    if (PlayerCreatureController *const controller = getPlayerController())
        controller->sendCommandQueueRemove(sequenceId);
    else
        unimplemented("PlayerCommandQueueHost::sendRemoveToServer: the player creature has no PlayerCreatureController: the removal is not sent");
}

void PlayerCommandQueueHost::sendSystemMessage(const Unicode::String &text) { uiHooks().sendSystemMessage(text); }

Unicode::String PlayerCommandQueueHost::localizeProse(const StringId &stringId, const Unicode::String &actor, const Unicode::String &target, const Unicode::String &other)
{
    return uiHooks().localizeProse(stringId, actor, target, other);
}

Unicode::String PlayerCommandQueueHost::localizeProseTargetStringId(const StringId &stringId, const StringId &target)
{
    return uiHooks().localizeProseTargetStringId(stringId, target);
}

Unicode::String PlayerCommandQueueHost::localize(const StringId &id) { return uiHooks().localize(id); }

bool PlayerCommandQueueHost::tryLocalize(const StringId &id, Unicode::String &result) { return uiHooks().tryLocalize(id, result); }

Unicode::String PlayerCommandQueueHost::getLocomotionText(int locomotion) { return uiHooks().getLocomotionText(locomotion); }
Unicode::String PlayerCommandQueueHost::getStateText(int state) { return uiHooks().getStateText(state); }
