// CuiConversationManager.cpp -- see CuiConversationManager.h for the seams.
#include "CuiConversationManager.h"

#include "CachedNetworkId.h"
#include "Crc.h"
#include "CuiChatTypes.h"
#include "CuiManagersHost.h"
#include "Emitter.h"
#include "Fatal.h"
#include "Message.h"
#include "Object.h"
#include "ProsePackageManagerClient.h"
#include "Random.h"
#include "Transceiver.h"
#include "UnicodeUtils.h"

#include <algorithm>
#include <cstdio>

namespace
{
    namespace Transceivers
    {
        MessageDispatch::Transceiver<const CuiConversationManager::Messages::ConsoleOutput::Payload &, CuiConversationManager::Messages::ConsoleOutput> consoleOutput;
        MessageDispatch::Transceiver<const CuiConversationManager::Messages::ResponsesChanged::Payload &, CuiConversationManager::Messages::ResponsesChanged> responsesChanged;
        MessageDispatch::Transceiver<const CuiConversationManager::Messages::TargetChanged::Payload &, CuiConversationManager::Messages::TargetChanged> targetChanged;
        MessageDispatch::Transceiver<const CuiConversationManager::Messages::ConversationEnded::Payload &, CuiConversationManager::Messages::ConversationEnded> conversationEnded;
    }

    MessageDispatch::Emitter *s_emitter = nullptr;
    CachedNetworkId s_targetId;
    CachedNetworkId s_lastTargetId;
    unsigned s_appearanceOverrideSharedTemplateCrc = 0;
    CuiConversationManager::StringVector s_responses;
    Unicode::String s_lastMessage;
    bool s_playerSelectedResponseSinceLastMessage = false;
    bool s_installed = false;
    bool s_singlePlayerDone = false;
    int s_testNumber = 0;

    const char *const cs_npcConversationSelect = "npcConversationSelect";
    const char *const cs_npcConversationStart = "npcConversationStart";
    const char *const cs_npcConversationStop = "npcConversationStop";
    const char *const cs_spaceConversation = "spaceConversation";

    void emitResponsesChanged()
    {
        s_emitter->emitMessage(MessageDispatch::MessageBase(CuiConversationManager::Messages::RESPONSES_CHANGED));
        const bool payload = true;
        Transceivers::responsesChanged.emitMessage(payload);
    }

    void emitMessageSpatial(const CachedNetworkId &source, const NetworkId &player, bool chatBoxOk, bool chatBubbleOk)
    {
        MessageQueueSpatialChat chat;
        chat.sourceId = source.getNetworkId().getValue();
        chat.targetId = player.getValue();
        chat.text = s_lastMessage;
        chat.volume = 255;
        CuiManagersHost::get().processSpatialChat(chat, chatBoxOk, chatBubbleOk);
    }

    // makeSinglePlayerResponses
    void makeSinglePlayerResponses()
    {
        CuiConversationManager::StringVector sv;
        ++s_testNumber;
        const int count = Random::random() % 5 + 1;
        for (int i = 0; i < count; ++i)
        {
            char buffer[64];
            std::snprintf(buffer, sizeof(buffer), "test %d response %d", s_testNumber, i);
            sv.push_back(Unicode::narrowToWide(buffer));
        }
        CuiConversationManager::setResponses(sv);
    }

    // a message text with an embedded out-of-band part: "text\0oob" -> the text with the prose packages of the oob appended
    void expandOutOfBand(const Unicode::String &msg, Unicode::String &text)
    {
        const size_t nullpos = msg.find(static_cast<Unicode::unicode_char_t>(0));
        if (nullpos != Unicode::String::npos)
        {
            text = msg.substr(0, nullpos);
            const Unicode::String oob = msg.substr(nullpos + 1);
            ProsePackageManagerClient::appendAllProsePackages(oob, text, -1, -1);
        }
        else
            text = msg;
    }
}

const char *const CuiConversationManager::Messages::RESPONSES_CHANGED = "CuiConversationManager::RESPONSES_CHANGED";
const char *const CuiConversationManager::Messages::TARGET_CHANGED = "CuiConversationManager::TARGET_CHANGED";
const char *const CuiConversationManager::cs_actionNames[6] = { "conversationResponse0", "conversationResponse1", "conversationResponse2", "conversationResponse3",
                                                                 "conversationResponse4", "conversationResponse5" };

void CuiConversationManager::install()
{
    s_emitter = new MessageDispatch::Emitter;
    CuiManagersHost::get().addConversationActions();
    s_appearanceOverrideSharedTemplateCrc = 0;
    s_installed = true;
}

void CuiConversationManager::remove()
{
    delete s_emitter;
    s_emitter = nullptr;
    CuiManagersHost::get().removeConversationActions();
    s_responses.clear();
    s_lastMessage.clear();
    s_installed = false;
}

bool CuiConversationManager::isInstalled() { return s_installed; }

void CuiConversationManager::resetForTest()
{
    s_targetId = NetworkId::cms_invalid;
    s_lastTargetId = NetworkId::cms_invalid;
    s_appearanceOverrideSharedTemplateCrc = 0;
    s_responses.clear();
    s_lastMessage.clear();
    s_playerSelectedResponseSinceLastMessage = false;
    s_singlePlayerDone = false;
    s_testNumber = 0;
}

bool CuiConversationManager::performAction(const std::string &id)
{
    for (int index = 0; index < 6; ++index)
    {
        if (id == cs_actionNames[index])
        {
            respond(s_targetId.getNetworkId(), index);
            return true;
        }
    }
    return false;
}

bool CuiConversationManager::respond(const NetworkId &id, int responseNum)
{
    if (id != s_targetId.getNetworkId())
        return false;
    if (!s_targetId.isValid())
        return false;
    if (responseNum < 0)
        return false;
    if (responseNum >= static_cast<int>(s_responses.size()))
        return false;

    CuiManagersHost &host = CuiManagersHost::get();
    if (!host.hasPlayer())
        return false;
    if (!host.playerHasController())                                               // Object +0x2C
        return false;

    s_playerSelectedResponseSinceLastMessage = true;
    if (!host.isOfflineMode())
    {
        static const uint32_t hash = Crc::normalizeAndCalculate(cs_npcConversationSelect);
        char buffer[32];
        std::snprintf(buffer, sizeof(buffer), "%i", responseNum);
        host.enqueueCommand(hash, NetworkId::cms_invalid, Unicode::narrowToWide(buffer));
        s_responses.clear();
        emitResponsesChanged();
        return true;
    }

    if (!s_singlePlayerDone)
    {
        issueMessage(Unicode::narrowToWide("This is a response"));
        makeSinglePlayerResponses();
    }
    else
    {
        issueMessage(Unicode::narrowToWide("This is the end"));
        onServerStopConversing(id);
    }
    s_singlePlayerDone = !s_singlePlayerDone;
    return true;
}

void CuiConversationManager::setResponses(const StringVector &responses)
{
    s_responses = responses;

    Unicode::String str;
    int i = 0;
    for (StringVector::iterator it = s_responses.begin(); it != s_responses.end(); ++it, ++i)
    {
        Unicode::String &msg = *it;
        const size_t nullpos = msg.find(static_cast<Unicode::unicode_char_t>(0));
        if (nullpos != Unicode::String::npos)
        {
            Unicode::String tmp = msg.substr(0, nullpos);
            const Unicode::String oob = msg.substr(nullpos + 1);
            ProsePackageManagerClient::appendAllProsePackages(oob, tmp, -1, -1);
            msg = tmp;
        }
        char buf[64];
        std::snprintf(buf, sizeof(buf), "%d", i);                                  // _itoa(i, buf, 10)
        str += Unicode::narrowToWide(buf);
        str.append(4, static_cast<Unicode::unicode_char_t>(' '));
        str += msg;
        str.append(1, static_cast<Unicode::unicode_char_t>('\n'));
    }

    emitResponsesChanged();
    Transceivers::consoleOutput.emitMessage(str);
}

void CuiConversationManager::getResponses(StringVector &result) { result = s_responses; }
const CuiConversationManager::StringVector &CuiConversationManager::getResponses() { return s_responses; }

void CuiConversationManager::issueMessage(const Unicode::String &msg)
{
    if (!s_targetId.isValid())
        Warning("invalid target in issueMessage\n");

    expandOutOfBand(msg, s_lastMessage);

    CuiManagersHost &host = CuiManagersHost::get();
    if (host.hasPlayer())
        emitMessageSpatial(s_targetId, host.getPlayerNetworkId(), true, false);                      // CuiSpatialChatManager::processMessage(chat, true, false)

    s_playerSelectedResponseSinceLastMessage = false;
}

const CachedNetworkId &CuiConversationManager::getTarget() { return s_targetId; }
unsigned CuiConversationManager::getAppearanceOverrideTemplateCrc() { return s_appearanceOverrideSharedTemplateCrc; }
const Unicode::String &CuiConversationManager::getLastMessage() { return s_lastMessage; }

void CuiConversationManager::setTarget(const NetworkId &id, unsigned appearanceOverrideSharedTemplateCrc)
{
    if (id == s_targetId.getNetworkId())
        return;

    CuiManagersHost &host = CuiManagersHost::get();
    host.clearChatBubblesFor(id);
    s_targetId = id;
    s_appearanceOverrideSharedTemplateCrc = appearanceOverrideSharedTemplateCrc;
    s_responses.clear();
    s_lastMessage.clear();
    s_emitter->emitMessage(MessageDispatch::MessageBase(Messages::TARGET_CHANGED));
    const bool payload = true;
    Transceivers::targetChanged.emitMessage(payload);

    if (host.hasPlayerCreature() && host.getPlayerSeatType() != 0)
        host.performAction(cs_spaceConversation, Unicode::String());
}

void CuiConversationManager::onServerStopConversing(const NetworkId &id)
{
    if (!(id == s_targetId.getNetworkId()) && !(id == s_lastTargetId.getNetworkId()))
        return;

    if (!s_playerSelectedResponseSinceLastMessage)
    {
        CuiManagersHost &host = CuiManagersHost::get();
        if (host.hasPlayer())
            emitMessageSpatial(s_targetId, host.getPlayerNetworkId(), false, true);                  // processMessage(chat, false, true)
    }

    s_lastTargetId = NetworkId::cms_invalid;
    setTarget(NetworkId::cms_invalid, 0);
    const bool payload = true;
    Transceivers::conversationEnded.emitMessage(payload);
}

void CuiConversationManager::start(const NetworkId &id)
{
    CuiManagersHost &host = CuiManagersHost::get();
    if (!host.hasPlayer())
        return;

    if (!(id == s_targetId.getNetworkId()))
    {
        if (s_targetId != NetworkId::cms_invalid)
            stop();
    }

    if (host.isOfflineMode())
    {
        setTarget(id, 0);
        issueMessage(Unicode::narrowToWide("This is my message"));
        makeSinglePlayerResponses();
        return;
    }

    static const uint32_t hash = Crc::normalizeAndCalculate(cs_npcConversationStart);
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%i %s", 0, "");                          // the first argument is NpcConversationData::CS_Player = 0
    host.enqueueCommand(hash, id, Unicode::narrowToWide(buffer));
}

bool CuiConversationManager::stop()
{
    CuiManagersHost &host = CuiManagersHost::get();
    if (!host.hasPlayer())
        return false;
    if (!s_targetId.isValid())
        return false;

    s_playerSelectedResponseSinceLastMessage = true;
    if (!host.isOfflineMode())
    {
        s_lastTargetId = s_targetId;
        setTarget(NetworkId::cms_invalid, 0);
        static const uint32_t hash = Crc::normalizeAndCalculate(cs_npcConversationStop);
        host.enqueueCommand(hash, NetworkId::cms_invalid, Unicode::String());
    }
    else
        setTarget(NetworkId::cms_invalid, 0);

    const bool payload = true;
    Transceivers::conversationEnded.emitMessage(payload);
    return true;
}
