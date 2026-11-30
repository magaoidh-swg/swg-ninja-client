// CuiInstantMessageManager.cpp -- see CuiInstantMessageManager.h for the state layout.
#include "CuiInstantMessageManager.h"

#include "AwayFromKeyBoardManager.h"
#include "CommunityManager.h"
#include "CuiChatManager.h"
#include "CuiChatSystemHost.h"
#include "CuiSounds.h"
#include "CuiStringIdsInstantMessage.h"
#include "Emitter.h"
#include "GameMessageEnvelope.h"
#include "GameMessages.h"
#include "Message.h"
#include "Receiver.h"
#include "StringId.h"
#include "Transceiver.h"
#include "UnicodeUtils.h"

#include <map>
#include <set>
#include <tuple>
#include <vector>

const float CuiInstantMessageManager::cs_expireTimeLimit = 60000.0f;

const Unicode::String CuiInstantMessageManager::ms_cmdTell = Unicode::narrowToWide("tell");
const Unicode::String CuiInstantMessageManager::ms_cmdTargetedTell = Unicode::narrowToWide("ttell");
const Unicode::String CuiInstantMessageManager::ms_cmdSend = Unicode::narrowToWide("send");
const Unicode::String CuiInstantMessageManager::ms_cmdRetell = Unicode::narrowToWide("retell");
const Unicode::String CuiInstantMessageManager::ms_cmdReply = Unicode::narrowToWide("reply");

namespace
{
    typedef CuiInstantMessageManager::MessageElement MessageElement;

    // one entry of the sent tells waiting for the answer of the chat server (std::map node of 0x4C bytes).  Implicit members of the image
    // ~MessageInfo; the MessageInfo / ChatAvatarId copy constructors (map value pair).
    struct MessageInfo
    {
        ChatAvatarId avatarId;
        float expireTime;
        Unicode::String message;
        bool wasReply;
        MessageInfo() : avatarId(CuiChatManager::emptyAvatarId()), expireTime(0.0f), wasReply(false) {}
    };

    typedef std::map<uint32_t, MessageInfo> MessageInfoMap;

    // The process state of the image.  Function local statics, created on first use (the original builds them with static initialisers).
    struct State
    {
        MessageInfoMap messageInfoMap;
        MessageElement outgoing;                      // LastMessage::outgoing
        MessageElement incoming;                      // LastMessage::incoming
        uint32_t lastSequenceId;
        State() : lastSequenceId(0)
        {
            outgoing.avatarId = CuiChatManager::emptyAvatarId();
            incoming.avatarId = CuiChatManager::emptyAvatarId();
        }
    };

    State &state()
    {
        static State s_state;
        return s_state;
    }

    namespace Transceivers
    {
        MessageDispatch::Transceiver<const CuiInstantMessageManager::Messages::MessageReceived::Payload &, CuiInstantMessageManager::Messages::MessageReceived> s_messageReceived;
        MessageDispatch::Transceiver<const CuiInstantMessageManager::Messages::MessageFailed::Payload &, CuiInstantMessageManager::Messages::MessageFailed> s_messageFailed;
    }

    namespace MessageNames
    {
        const char *const ChatInstantMessageToClient = "ChatInstantMessageToClient";
        const char *const ChatOnSendInstantMessage = "ChatOnSendInstantMessage";
    }

    // the strict weak order of the std::set<ChatAvatarId> (ChatAvatarId::operator<: game, then galaxy, then name)
    struct AvatarIdLess
    {
        bool operator()(const ChatAvatarId &a, const ChatAvatarId &b) const { return std::tie(a.game, a.galaxy, a.name) < std::tie(b.game, b.galaxy, b.name); }
    };

    typedef std::vector<ChatAvatarId> TargetVector;

    const Unicode::unicode_char_t s_targetSeparator[2] = { ',', 0 };

    bool getTargets(const Unicode::String &str, TargetVector &targets)
    {
        CuiChatSystemHost &host = CuiChatSystemHost::get();
        Unicode::String token;
        size_t endpos = 0;
        size_t startpos = 0;
        while (Unicode::getFirstToken(str, startpos, endpos, token, s_targetSeparator))
        {
            ChatAvatarId avatarId = CuiChatManager::emptyAvatarId();
            if (!host.constructChatAvatarId(Unicode::wideToNarrow(token), avatarId))
                return false;
            targets.push_back(avatarId);
            if (endpos == Unicode::String::npos)
                break;
            startpos = endpos + 1;
        }
        return true;
    }

    // `result += im_no_message` when there is nothing left after trimming, otherwise the message goes out as a reply
    bool sendReplyRetell(const MessageElement &elem, const Unicode::String &str, Unicode::String &result)
    {
        const Unicode::String message = Unicode::getTrim(str);                              // all white space input comes back unchanged
        if (message.empty())
        {
            result += CuiStringIdsInstantMessage::im_no_message().localize();
            return false;
        }
        const Unicode::String oob;
        CuiInstantMessageManager::sendMessageToCharacter(elem.avatarId, message, oob, true);
        return true;
    }

    // the Listener (receiveMessage)
    class Listener : public MessageDispatch::Receiver
    {
    public:
        Listener() : MessageDispatch::Receiver()
        {
            connectToMessage(MessageNames::ChatInstantMessageToClient);
            connectToMessage(MessageNames::ChatOnSendInstantMessage);
        }
        virtual ~Listener() {}

        virtual void receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
        {
            const GameMessageEnvelope *const envelope = dynamic_cast<const GameMessageEnvelope *>(&message);
            if (!envelope)
                return;

            if (message.isType(MessageNames::ChatInstantMessageToClient))
            {
                Archive::ReadIterator ri = envelope->getReadIterator();
                const ChatInstantMessageToClient msg(ri);
                CuiInstantMessageManager::receiveMessage(msg.getFrom(), msg.getMessage());
                return;
            }
            if (!message.isType(MessageNames::ChatOnSendInstantMessage))
                return;

            Archive::ReadIterator ri = envelope->getReadIterator();
            const ChatOnSendInstantMessage msg(ri);
            CuiChatSystemHost &host = CuiChatSystemHost::get();
            MessageInfoMap &infoMap = state().messageInfoMap;
            const MessageInfoMap::iterator it = infoMap.find(msg.getSequence());

            Unicode::String result;
            if (it == infoMap.end())
            {
                // "UKNOWN" (sic): the answer of a tell this client does not remember
                const ChatAvatarId unknown = CuiChatManager::parseAvatarId("UKNOWN");
                result = host.prosify(unknown, CuiStringIdsInstantMessage::im_failed_unknown_prose());
            }
            else
            {
                const MessageInfo &info = it->second;
                const unsigned int chatResult = msg.getResult();
                if (chatResult == CuiInstantMessageManager::CR_destAvatarDoesntExist)
                    result = host.prosify(info.avatarId, CuiStringIdsInstantMessage::im_recipient_offline_prose());
                else if (chatResult == CuiInstantMessageManager::CR_ignored)
                    result = host.prosify(info.avatarId, CuiStringIdsInstantMessage::im_recipient_ignored_prose());
                else if (chatResult == CuiInstantMessageManager::CR_noPrivileges)
                    result = host.prosify(info.avatarId, CuiStringIdsInstantMessage::im_failed_insufficient_privs_prose());
                else if (chatResult == CuiInstantMessageManager::CR_success)
                {
                    if (info.wasReply)
                        result = host.prosify(info.avatarId, info.message, CuiStringIdsInstantMessage::im_success_reply_prose());
                    else
                        result = host.prosify(info.avatarId, info.message, CuiStringIdsInstantMessage::im_success_prose());
                }
                else
                    result = host.prosify(info.avatarId, CuiStringIdsInstantMessage::im_failed_unknown_prose());
                infoMap.erase(it);
            }
            Transceivers::s_messageFailed.emitMessage(result);
        }
    };

    Listener *s_listener = nullptr;
    bool s_installed = false;
}

// ---- install / remove ---------------------------------------------------------------------------------------------------------------------------------------------
void CuiInstantMessageManager::install()
{
    s_listener = new Listener;
    s_installed = true;
}

void CuiInstantMessageManager::remove()
{
    delete s_listener;
    s_listener = nullptr;
    s_installed = false;
}

bool CuiInstantMessageManager::isInstalled() { return s_installed; }

// ---- sending ------------------------------------------------------------------------------------------------------------------------------------------------------
bool CuiInstantMessageManager::sendMessageToCharacter(const std::string &targetName, const Unicode::String &message, const Unicode::String &outOfBand, bool isReply)
{
    ChatAvatarId avatarId = CuiChatManager::emptyAvatarId();
    if (CuiChatSystemHost::get().constructChatAvatarId(targetName, avatarId))
    {
        sendMessageToCharacter(avatarId, message, outOfBand, isReply);
        return true;
    }
    return false;
}

void CuiInstantMessageManager::sendMessageToCharacter(const ChatAvatarId &avatarId, const Unicode::String &message, const Unicode::String &outOfBand, bool isReply)
{
    CuiChatSystemHost &host = CuiChatSystemHost::get();
    State &s = state();

    const uint32_t sequence = ++s.lastSequenceId;
    const ChatInstantMessageToCharacter msg(avatarId, message, outOfBand, sequence);
    host.sendNetworkMessage(msg, true);                                                // GameNetwork::send

    if (!isReply)
    {
        s.outgoing.avatarId = avatarId;
        s.outgoing.message = message;
    }

    const float currentTime = host.getElapsedTime();
    MessageInfo &info = s.messageInfoMap[sequence];
    info.avatarId = avatarId;
    info.expireTime = currentTime + cs_expireTimeLimit;
    info.message = message;
    info.wasReply = isReply;

    // forget the answers that stayed out for too long: the keys are visited in order, the expired ones erased
    for (MessageInfoMap::iterator it = s.messageInfoMap.begin(); it != s.messageInfoMap.end();)
    {
        if (currentTime <= it->second.expireTime)
            ++it;
        else
            s.messageInfoMap.erase(it++);
    }

    if (host.getSinglePlayer())                                                        // no server, the tell comes back at once
    {
        receiveMessage(avatarId, message);
        Unicode::String result;
        if (isReply)
            result = host.prosify(avatarId, message, CuiStringIdsInstantMessage::im_success_reply_prose());
        else
            result = host.prosify(avatarId, message, CuiStringIdsInstantMessage::im_success_prose());
        Transceivers::s_messageFailed.emitMessage(result);
    }
}

// ---- receiving ----------------------------------------------------------------------------------------------------------------------------------------------------
void CuiInstantMessageManager::receiveMessage(const ChatAvatarId &avatarId, const Unicode::String &message)
{
    if (CommunityManager::isIgnored(Unicode::narrowToWide(avatarId.name)))              // the sender is on the ignore list
        return;

    State &s = state();
    if (&avatarId != &s.incoming.avatarId)
    {
        s.incoming.avatarId.game = avatarId.game;
        s.incoming.avatarId.galaxy = avatarId.galaxy;
        s.incoming.avatarId.name = avatarId.name;
    }
    if (&message != &s.incoming.message)
        s.incoming.message = message;

    Transceivers::s_messageReceived.emitMessage(s.incoming);
    CuiChatSystemHost::get().playSound(CuiSounds::incoming_im());

    // away from the keyboard: answer once, unless this tell is itself an auto response
    if (AwayFromKeyBoardManager::isAwayFromKeyBoard())
    {
        const Unicode::String prefix = CuiStringIdsAwayFromKeyBoard::away_from_keyboard_automatic_response_prefix().localize();
        if (message.find(prefix) == Unicode::String::npos)
        {
            const Unicode::String response = AwayFromKeyBoardManager::getAutomaticResponseMessagePrefix() + AwayFromKeyBoardManager::getAutomaticResponseMessage();
            sendMessageToCharacter(avatarId, response, Unicode::String(), false);
        }
    }
}

// ---- the chat line commands ----------------------------------------------------------------------------------------------------------------------------------------
bool CuiInstantMessageManager::tell(const Unicode::String &str, Unicode::String &result)
{
    Unicode::String token;
    size_t endpos = 0;
    if (!Unicode::getFirstToken(str, 0, endpos, token))
    {
        result += CuiStringIdsInstantMessage::im_tell_usage().localize();
        return false;
    }

    TargetVector tv;
    if (!getTargets(token, tv))
    {
        result += CuiStringIdsInstantMessage::im_bad_target_format().localize();
        return false;
    }
    if (tv.empty())
    {
        result += CuiStringIdsInstantMessage::im_no_targets().localize();
        return false;
    }
    if (endpos == Unicode::String::npos)
    {
        result += CuiStringIdsInstantMessage::im_no_message().localize();
        return false;
    }

    const Unicode::String message = str.substr(endpos + 1);
    if (message.empty())
    {
        result += CuiStringIdsInstantMessage::im_no_message().localize();
        return false;
    }

    CuiChatSystemHost &host = CuiChatSystemHost::get();
    std::set<ChatAvatarId, AvatarIdLess> sentTo;
    for (TargetVector::const_iterator it = tv.begin(); it != tv.end(); ++it)
    {
        const ChatAvatarId &avatarId = *it;
        if (sentTo.find(avatarId) != sentTo.end())
        {
            result += host.prosify(avatarId, CuiStringIdsInstantMessage::im_message_dupe_discarded_prose());
            result.append(1, static_cast<Unicode::unicode_char_t>('\n'));
            continue;
        }
        sendMessageToCharacter(avatarId, message, Unicode::String(), false);
        sentTo.insert(avatarId);
    }

    if (tv.size() != 1)
        result += CuiStringIdsInstantMessage::im_messages_sent().localize();
    return true;
}

bool CuiInstantMessageManager::reply(const Unicode::String &str, Unicode::String &result)
{
    State &s = state();
    if (s.incoming.avatarId.name.empty())
    {
        result += CuiStringIdsInstantMessage::im_no_reply_target().localize();
        return false;
    }
    return sendReplyRetell(s.incoming, str, result);
}

bool CuiInstantMessageManager::retell(const Unicode::String &str, Unicode::String &result)
{
    State &s = state();
    if (s.outgoing.avatarId.name.empty())
    {
        result += CuiStringIdsInstantMessage::im_no_retell_target().localize();
        return false;
    }
    return sendReplyRetell(s.outgoing, str, result);
}

bool CuiInstantMessageManager::targetedTell(const Unicode::String &str, Unicode::String &result)
{
    CuiChatSystemHost &host = CuiChatSystemHost::get();
    Unicode::String targetName;
    switch (host.getTargetedTellTarget(targetName))
    {
    case CuiChatSystemHost::TTT_noPlayerCreature:
        return false;
    case CuiChatSystemHost::TTT_notAPlayer:
        result += CuiStringIdsInstantMessage::im_ttell_no_target().localize();
        return false;
    case CuiChatSystemHost::TTT_player:
        break;
    }

    const Unicode::String message = Unicode::getTrim(str);
    if (message.empty())
    {
        result += CuiStringIdsInstantMessage::im_no_message().localize();
        return false;
    }

    const std::string name = Unicode::wideToNarrow(targetName);
    std::string firstName;
    size_t dummy = 0;
    if (!Unicode::getFirstToken(name, 0, dummy, firstName))
        return false;

    sendMessageToCharacter(firstName, message, Unicode::String(), false);
    return true;
}

const ChatAvatarId &CuiInstantMessageManager::getLastChatId() { return state().incoming.avatarId; }

// ---- test support -----------------------------------------------------------------------------------------------------------------------------------------------------
MessageDispatch::Receiver *CuiInstantMessageManager::getReceiver() { return s_listener; }
size_t CuiInstantMessageManager::getMessageInfoCountForTest() { return state().messageInfoMap.size(); }
bool CuiInstantMessageManager::hasMessageInfoForTest(unsigned int sequenceId) { return state().messageInfoMap.find(sequenceId) != state().messageInfoMap.end(); }
unsigned int CuiInstantMessageManager::getLastSequenceIdForTest() { return state().lastSequenceId; }
const CuiInstantMessageManager::MessageElement &CuiInstantMessageManager::getIncomingForTest() { return state().incoming; }
const CuiInstantMessageManager::MessageElement &CuiInstantMessageManager::getOutgoingForTest() { return state().outgoing; }

std::vector<CuiInstantMessageManager::MessageInfoForTest> CuiInstantMessageManager::getMessageInfosForTest()
{
    std::vector<MessageInfoForTest> out;
    for (MessageInfoMap::const_iterator it = state().messageInfoMap.begin(); it != state().messageInfoMap.end(); ++it)
    {
        MessageInfoForTest e;
        e.sequenceId = it->first;
        e.avatarId = it->second.avatarId;
        e.expireTime = it->second.expireTime;
        e.message = it->second.message;
        e.wasReply = it->second.wasReply;
        out.push_back(e);
    }
    return out;
}

void CuiInstantMessageManager::resetForTest()
{
    remove();
    State &s = state();
    s.messageInfoMap.clear();
    s.outgoing = MessageElement();
    s.outgoing.avatarId = CuiChatManager::emptyAvatarId();
    s.incoming = MessageElement();
    s.incoming.avatarId = CuiChatManager::emptyAvatarId();
    s.lastSequenceId = 0;
}
