// PlayerCommandQueueHost.h -- the network link of the ClientCommandQueue: the implementation of ClientCommandQueue::Host that sends the queued commands to
// the server through the PlayerCreatureController of the player creature, and reaches the game objects through the real classes.
//
#ifndef SWG_CLIENT_GAME_PLAYER_PLAYERCOMMANDQUEUEHOST_H
#define SWG_CLIENT_GAME_PLAYER_PLAYERCOMMANDQUEUEHOST_H

#include "ClientCommandQueue.h"

class CreatureObject;
class PlayerCreatureController;

class PlayerCommandQueueHost : public ClientCommandQueue::Host
{
public:
    struct UiHooks
    {
        // CuiSystemMessageManager::sendFakeSystemMessage(text, false).  Default: logs UNIMPLEMENTED, nothing is shown.
        void (*sendSystemMessage)(const Unicode::String &text);
        // CuiStringVariables prose package with the three plain text tokens / with a StringId in the target token.  Defaults: the
        // localized text of the string id without substitution (logs UNIMPLEMENTED).
        Unicode::String (*localizeProse)(const StringId &id, const Unicode::String &actor, const Unicode::String &target, const Unicode::String &other);
        Unicode::String (*localizeProseTargetStringId)(const StringId &id, const StringId &target);
        // locomotion / state names (localized with StringId::localize).  Defaults: empty text (logs UNIMPLEMENTED).
        Unicode::String (*getLocomotionText)(int locomotion);
        Unicode::String (*getStateText)(int state);
        // StringId::localize / localize(String &) (LocalizationManager must be installed).  Defaults: the real functions.
        Unicode::String (*localize)(const StringId &id);
        bool (*tryLocalize)(const StringId &id, Unicode::String &result);
    };
    static UiHooks &uiHooks();
    static void resetUiHooks();

    // the creature the commands belong to: Game::getPlayerCreature, found through CommandCppFuncs::services
    static CreatureObject *getPlayerCreature();
    // the controller of the player creature (NULL when it is not a PlayerCreatureController)
    static PlayerCreatureController *getPlayerController();

    // makes this host the one of the ClientCommandQueue (ClientCommandQueue::setHost)
    static void install();

    virtual bool hasPlayer() const;
    virtual bool hasPlayerCreature() const;
    virtual NetworkId getPlayerNetworkId() const;
    virtual NetworkId getPlayerIntendedTarget() const;
    virtual NetworkId findObjectByName(const Unicode::String &name) const;
    virtual bool isTestIoWinMode() const;
    virtual void sendCommandToServer(uint32_t sequenceId, uint32_t commandHash, const NetworkId &target, const Unicode::String &params);
    virtual void sendRemoveToServer(uint32_t sequenceId);
    virtual void sendSystemMessage(const Unicode::String &text);
    virtual Unicode::String localizeProse(const StringId &stringId, const Unicode::String &actor, const Unicode::String &target, const Unicode::String &other);
    virtual Unicode::String localizeProseTargetStringId(const StringId &stringId, const StringId &target);
    virtual Unicode::String localize(const StringId &id);
    virtual bool tryLocalize(const StringId &id, Unicode::String &result);
    virtual Unicode::String getLocomotionText(int locomotion);
    virtual Unicode::String getStateText(int state);
};

#endif
