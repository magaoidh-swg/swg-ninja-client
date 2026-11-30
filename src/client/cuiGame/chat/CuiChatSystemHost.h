// CuiChatSystemHost.h -- what the instant message manager (tells) and the chat room manager listener need from the rest of the client.
//
// Every method names the original function it stands for.  The defaults forward to the reconstructed classes (CuiManagersHost for Game / GameNetwork, CuiChatManager for
// the avatar ids and the prose, CuiSoundManager, CommandCppFuncs::services().printToChat for the chat window line) so that the installed hosts of those classes serve this one
// too; a test installs its own CuiChatSystemHost to replace the leaves on both sides of a differential test.
//
#ifndef SWG_CLIENT_CUIGAME_CHAT_CUICHATSYSTEMHOST_H
#define SWG_CLIENT_CUIGAME_CHAT_CUICHATSYSTEMHOST_H

#include "NetworkId.h"
#include "Unicode.h"

#include <string>

class GameNetworkMessage;
class StringId;
struct ChatAvatarId;

class CuiChatSystemHost
{
public:
    virtual ~CuiChatSystemHost() {}

    // ---- Game ----------------------------------------------------------------------------------------------------------------------------------------
    virtual bool getSinglePlayer();                                        // Game::getSinglePlayer
    virtual float getElapsedTime();                                        // Game::getElapsedTime
    virtual bool hasPlayer();                                              // Game::getPlayer != 0
    virtual NetworkId getPlayerNetworkId();                                // Object::getNetworkId of the player
    virtual void sendNetworkMessage(const GameNetworkMessage &message, bool reliable);   // GameNetwork::send

    // ---- the chat library -------------------------------------------------------------------------------------------------------------------------------
    virtual bool constructChatAvatarId(const std::string &name, ChatAvatarId &avatarId);                                 // CuiChatManager::constructChatAvatarId
    virtual Unicode::String prosify(const ChatAvatarId &actor, const StringId &stringId);                               // CuiChatManager::prosify
    virtual Unicode::String prosify(const ChatAvatarId &actor, const Unicode::String &otherText, const StringId &stringId);   // CuiChatManager::prosify

    // ---- user interface --------------------------------------------------------------------------------------------------------------------------------
    virtual void playSound(const std::string &name);                       // CuiSoundManager::play
    virtual void printToChat(const Unicode::String &text);                 // CuiChatRoomManager::sendPrelocalizedChat / Game chat output

    // The look-at target of the player creature for /ttell: Game::getPlayerCreature, its CachedNetworkId at +0x598, the
    // dynamic_cast to TangibleObject, TangibleObject::isPlayer or ShipObject::isPlayerControlled.
    enum TargetedTellTarget
    {
        TTT_noPlayerCreature,       // Game::getPlayerCreature() is 0
        TTT_notAPlayer,             // no look-at target, not a tangible object, or neither a player nor a player controlled ship
        TTT_player                  // `localizedName` holds ClientObject::getLocalizedName of the target
    };
    virtual TargetedTellTarget getTargetedTellTarget(Unicode::String &localizedName);

    static void unimplemented(const char *what);                           // logs "UNIMPLEMENTED: <what>" once per distinct text
    static void setHost(CuiChatSystemHost *host);                          // 0 restores the default host
    static CuiChatSystemHost &get();
};

#endif
