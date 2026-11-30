// CuiPersistentMessageManager.cpp -- see CuiPersistentMessageManager.h for the data layout and the seams.
#include "CuiPersistentMessageManager.h"

#include "AttachmentData.h"
#include "AuctionToken.h"
#include "ChatMessages.h"
#include "CuiChatManager.h"
#include "CuiManagersHost.h"
#include "CuiStringIdsPersistentMessage.h"
#include "CuiStringVariablesManager.h"
#include "CuiSystemMessageManager.h"
#include "Emitter.h"
#include "Fatal.h"
#include "GameMessageEnvelope.h"
#include "GameMessages.h"
#include "Message.h"
#include "OutOfBand.h"
#include "OutOfBandPackager.h"
#include "ProsePackage.h"
#include "ProsePackageManagerClient.h"
#include "Receiver.h"
#include "StringId.h"
#include "Transceiver.h"
#include "UnicodeUtils.h"
#include "WaypointData.h"

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <map>

const float CuiPersistentMessageManager::cs_expireTimeLimit = 1000.0f * 60.0f;
const float CuiPersistentMessageManager::cs_bodyRequestInterval = 5.0f;
const float CuiPersistentMessageManager::cs_deleteInterval = 0.1f;
const float CuiPersistentMessageManager::cs_newMailSoundInterval = 5.0f;

namespace
{
    typedef CuiPersistentMessageManager::Data Data;
    typedef CuiPersistentMessageManager::Attachments Attachments;

    // the failure bookkeeping of a sent mail (map<uint, MessageInfo>, node 0x48: key, name 0x14, subject 0x20, body 0x2C, oob 0x38, expire 0x44)
    struct MessageInfo
    {
        std::string name;
        Unicode::String subject;
        Unicode::String body;
        Unicode::String oob;
        float expireTime;
    };

    std::map<uint32_t, MessageInfo> s_messageInfoMap;
    std::map<uint32_t, Data> s_dataMap;                        // node 0x6C
    std::map<uint32_t, Attachments> s_attachmentMap;           // node 0x20
    std::vector<uint32_t> s_requestMessageBodyList;
    std::vector<uint32_t> s_requestMessageDeleteList;

    float s_requestMessageBodyTimer = 0.0f;
    float s_requestMessageDeleteTimer = 0.0f;
    float s_emailSoundTimer = 0.0f;
    bool s_hasNewMail = false;
    bool s_waitingForBodiesToWriteEmailsToDisk = false;
    bool s_debugOutput = false;
    bool s_installed = false;
    int s_compositionWindowCount = 0;
    uint32_t s_sequence = 0;
    int s_deleteAllCount = 0;                                  // "count" of the 3 responses hack

    const char *const cs_chatPersistentMessageToClient = "ChatPersistentMessageToClient";
    const char *const cs_chatOnSendPersistentMessage = "ChatOnSendPersistentMessage";
    const char *const cs_chatOnDeleteAllPersistentMessages = "ChatOnDeleteAllPersistentMessages";

    namespace Transceivers
    {
        MessageDispatch::Transceiver<const CuiPersistentMessageManager::Messages::HeaderReceived::Payload &, CuiPersistentMessageManager::Messages::HeaderReceived> headerReceived;
        MessageDispatch::Transceiver<const CuiPersistentMessageManager::Messages::BodyReceived::Payload &, CuiPersistentMessageManager::Messages::BodyReceived> bodyReceived;
        MessageDispatch::Transceiver<const CuiPersistentMessageManager::Messages::MessageFailed::Payload &, CuiPersistentMessageManager::Messages::MessageFailed> messageFailed;
        MessageDispatch::Transceiver<const ClientObject &, CuiPersistentMessageManager::Messages::AttachObject> attachObject;
        MessageDispatch::Transceiver<const CuiPersistentMessageManager::Messages::StartComposing::Payload &, CuiPersistentMessageManager::Messages::StartComposing> startComposing;
        MessageDispatch::Transceiver<const CuiPersistentMessageManager::Messages::EmailListChanged::Payload &, CuiPersistentMessageManager::Messages::EmailListChanged> emailListChanged;
    }

    void debugPrint(const char *format, ...)
    {
        if (!s_debugOutput)
            return;
        char buffer[512];
        va_list args;
        va_start(args, format);
        std::vsnprintf(buffer, sizeof(buffer), format, args);
        va_end(args);
        FoundationDebug::report(3, buffer);        // Report::setFlags(3) + Report::printf
    }

    // attachments
    void deleteAttachments(Attachments &attachments)
    {
        for (Attachments::iterator i = attachments.begin(); i != attachments.end(); ++i)
            delete *i;
        attachments.clear();
    }

    void deleteAttachmentsForId(uint32_t id)
    {
        std::map<uint32_t, Attachments>::iterator it = s_attachmentMap.find(id);
        if (it != s_attachmentMap.end())
        {
            deleteAttachments(it->second);
            s_attachmentMap.erase(it);
        }
    }

    void setAttachments(uint32_t id, Attachments &attachments)
    {
        std::map<uint32_t, Attachments>::iterator it = s_attachmentMap.find(id);
        if (it != s_attachmentMap.end())
        {
            deleteAttachments(it->second);
            if (attachments.empty())
            {
                s_attachmentMap.erase(it);
                return;
            }
            if (&it->second != &attachments)
                it->second = attachments;
        }
        if (!attachments.empty())
            s_attachmentMap[id] = attachments;
    }

    void emptyMailNow()
    {
        CuiManagersHost &host = CuiManagersHost::get();
        if (host.hasPlayer())
        {
            const int64_t player = host.getPlayerNetworkId().getValue();
            ChatDeleteAllPersistentMessages msg(player, player);
            host.sendNetworkMessage(msg, true);
            for (std::map<uint32_t, Attachments>::iterator i = s_attachmentMap.begin(); i != s_attachmentMap.end(); ++i)
                deleteAttachments(i->second);
            s_dataMap.clear();
            s_attachmentMap.clear();
            const bool changed = true;
            Transceivers::emailListChanged.emitMessage(changed);
        }
    }

    Data makeDefaultData()          // every string empty, headerOnly = true, status 0
    {
        Data d;
        d.game.clear();
        d.galaxy.clear();
        d.mailId = 0;
        d.headerOnly = 1;
        d.status = 0;
        d.timestamp = 0;
        return d;
    }

    // the Listener (vtable, receiveMessage)
    class Listener : public MessageDispatch::Receiver
    {
    public:
        Listener() : MessageDispatch::Receiver()
        {
            connectToMessage(cs_chatPersistentMessageToClient);
            connectToMessage(cs_chatPersistentMessageToClient);
            connectToMessage(cs_chatOnDeleteAllPersistentMessages);
        }
        virtual ~Listener() {}

        virtual void receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
        {
            const GameMessageEnvelope *const envelope = dynamic_cast<const GameMessageEnvelope *>(&message);
            if (!envelope)
                return;

            if (message.isType(cs_chatOnDeleteAllPersistentMessages))
            {
                // "a hack since I get 3 response messages from the ChatServer for this": only every third one is shown
                if (s_deleteAllCount % 3 == 0)
                {
                    Archive::ReadIterator ri = envelope->getReadIterator();
                    const ChatOnDeleteAllPersistentMessages msg(ri);
                    CuiStringVariablesData data;
                    data.targetName = Unicode::narrowToWide(msg.getTargetName());
                    Unicode::String resultMessage;
                    CuiStringVariablesManager::process(msg.getSuccess() ? CuiStringIdsPersistentMessage::delete_all_mail_success() : CuiStringIdsPersistentMessage::delete_all_mail_fail(),
                                                       data, resultMessage);
                    CuiSystemMessageManager::sendFakeSystemMessage(resultMessage, false);
                }
                ++s_deleteAllCount;
            }

            if (message.isType(cs_chatPersistentMessageToClient))
            {
                Archive::ReadIterator ri = envelope->getReadIterator();
                const ChatPersistentMessageToClient msg(ri);
                CuiPersistentMessageManager::receiveMessage(msg.getData());
            }
            else if (message.isType(cs_chatOnSendPersistentMessage))
            {
                Archive::ReadIterator ri = envelope->getReadIterator();
                const ChatOnSendPersistentMessage msg(ri);
                const int chatResult = static_cast<int>(msg.getResult());
                if (chatResult != 0 && chatResult != 23)                                // CHATRESULT_SUCCESS / ERR_IGNORING
                {
                    std::map<uint32_t, MessageInfo>::const_iterator it = s_messageInfoMap.find(msg.getSequence());
                    Unicode::String result;
                    if (it == s_messageInfoMap.end())
                        CuiStringIdsPersistentMessage::failed_unknown().localize(result);
                    else
                    {
                        const MessageInfo &info = it->second;
                        if (chatResult == 4)                                           // ERR_DESTAVATARDOESNTEXIST
                        {
                            CuiStringVariablesManager::process(CuiStringIdsPersistentMessage::recipient_invalid_prose(), Unicode::String(), Unicode::narrowToWide(info.name),
                                                               Unicode::String(), result);
                            Unicode::String subject = StringId::decodeString(info.subject);
                            const Unicode::String prefix = CuiStringIdsPersistentMessage::returned_mail_prefix().localize();
                            if (subject.compare(0, prefix.size(), prefix) != 0)
                                subject = prefix + subject;
                            CuiPersistentMessageManager::startComposingNewMessage(info.name, subject, info.body, info.oob);
                        }
                        else
                            CuiStringVariablesManager::process(CuiStringIdsPersistentMessage::failed_unknown_prose(), Unicode::String(), Unicode::narrowToWide(info.name),
                                                               Unicode::String(), result);
                    }
                    Transceivers::messageFailed.emitMessage(result);
                    CuiManagersHost::get().createInfoBox(result);
                }
            }
        }
    };

    Listener *s_listener = nullptr;
    bool s_callbackInstalled = false;         // MyCallback: only the message box closed callback, reached through onEmptyMailBoxClosed

}

// ---- install / remove / clear ----------------------------------------------------------------------------------------------------------------------------------------------
void CuiPersistentMessageManager::install()
{
    s_listener = new Listener;
    s_callbackInstalled = true;
    s_installed = true;
}

void CuiPersistentMessageManager::remove()
{
    clear();
    delete s_listener;
    s_listener = nullptr;
    s_callbackInstalled = false;
    s_installed = false;
}

bool CuiPersistentMessageManager::isInstalled() { return s_installed; }
MessageDispatch::Receiver *CuiPersistentMessageManager::getReceiver() { return s_listener; }

void CuiPersistentMessageManager::clear()
{
    debugPrint("---> CuiPersistentMessageManager::clear () %d messages.\n", static_cast<int>(s_dataMap.size()));
    for (std::map<uint32_t, Attachments>::iterator i = s_attachmentMap.begin(); i != s_attachmentMap.end(); ++i)
        deleteAttachments(i->second);
    s_attachmentMap.clear();
    s_dataMap.clear();
    s_waitingForBodiesToWriteEmailsToDisk = false;
    checkNewMailStatus(false);
}

void CuiPersistentMessageManager::setDebugOutput(bool enable) { s_debugOutput = enable; }

void CuiPersistentMessageManager::resetForTest()
{
    for (std::map<uint32_t, Attachments>::iterator i = s_attachmentMap.begin(); i != s_attachmentMap.end(); ++i)
        deleteAttachments(i->second);
    s_attachmentMap.clear();
    s_dataMap.clear();
    s_messageInfoMap.clear();
    s_requestMessageBodyList.clear();
    s_requestMessageDeleteList.clear();
    s_requestMessageBodyTimer = s_requestMessageDeleteTimer = s_emailSoundTimer = 0.0f;
    s_hasNewMail = false;
    s_waitingForBodiesToWriteEmailsToDisk = false;
    s_compositionWindowCount = 0;
    s_sequence = 0;
    s_deleteAllCount = 0;
    s_debugOutput = false;
}

size_t CuiPersistentMessageManager::getMessageInfoCountForTest() { return s_messageInfoMap.size(); }
size_t CuiPersistentMessageManager::getPendingBodyRequestCountForTest() { return s_requestMessageBodyList.size(); }
size_t CuiPersistentMessageManager::getPendingDeleteCountForTest() { return s_requestMessageDeleteList.size(); }
bool CuiPersistentMessageManager::isWaitingForBodiesForTest() { return s_waitingForBodiesToWriteEmailsToDisk; }
void CuiPersistentMessageManager::setWaitingForBodiesToWriteEmailsToDisk(bool waiting) { s_waitingForBodiesToWriteEmailsToDisk = waiting; }

void CuiPersistentMessageManager::update(float deltaTime)
{
    s_requestMessageBodyTimer -= deltaTime;
    s_requestMessageDeleteTimer -= deltaTime;
    s_emailSoundTimer -= deltaTime;

    CuiManagersHost &host = CuiManagersHost::get();
    if (!s_requestMessageBodyList.empty() && s_requestMessageBodyTimer <= 0.0f)
    {
        s_requestMessageBodyTimer = cs_bodyRequestInterval;
        const uint32_t id = s_requestMessageBodyList.back();
        s_requestMessageBodyList.pop_back();
        std::map<uint32_t, Data>::const_iterator it = s_dataMap.find(id);
        if (it != s_dataMap.end() && it->second.headerOnly != 0)
        {
            const ChatRequestPersistentMessage msg(0, id);
            host.sendNetworkMessage(msg, true);
        }
    }

    if (!s_requestMessageDeleteList.empty() && s_requestMessageDeleteTimer <= 0.0f)
    {
        s_requestMessageDeleteTimer = cs_deleteInterval;
        const uint32_t id = s_requestMessageDeleteList.back();
        s_requestMessageDeleteList.pop_back();
        const ChatDeletePersistentMessage msg(id);
        host.sendNetworkMessage(msg, true);
        debugPrint("---> CuiPersistentMessageManager::PM deleted(%d)\n", static_cast<int>(id));
    }
}

// ---- the store ------------------------------------------------------------------------------------------------------------------------------------------------------------------
const CuiPersistentMessageManager::Data *CuiPersistentMessageManager::getData(uint32_t id)
{
    std::map<uint32_t, Data>::const_iterator it = s_dataMap.find(id);
    return it != s_dataMap.end() ? &it->second : nullptr;
}

const CuiPersistentMessageManager::Attachments *CuiPersistentMessageManager::getAttachments(uint32_t id)
{
    std::map<uint32_t, Attachments>::const_iterator it = s_attachmentMap.find(id);
    return it != s_attachmentMap.end() ? &it->second : nullptr;
}

void CuiPersistentMessageManager::getDataVector(DataVector &dv)
{
    dv.clear();
    for (std::map<uint32_t, Data>::const_iterator i = s_dataMap.begin(); i != s_dataMap.end(); ++i)
        dv.push_back(i->second);
}

void CuiPersistentMessageManager::setHasNewMail(bool b) { s_hasNewMail = b; }
bool CuiPersistentMessageManager::hasNewMail() { return s_hasNewMail; }
void CuiPersistentMessageManager::setCompositionWindowCount(int count) { s_compositionWindowCount = count; }
int CuiPersistentMessageManager::getCompositionWindowCount() { return s_compositionWindowCount; }

void CuiPersistentMessageManager::checkNewMailStatus(bool status)
{
    if (!status)
    {
        if (s_hasNewMail)
        {
            for (std::map<uint32_t, Data>::const_iterator i = s_dataMap.begin(); i != s_dataMap.end(); ++i)
                if (i->second.status == 'N')
                    return;
            setHasNewMail(false);
        }
    }
    else if (!s_hasNewMail)
    {
        for (std::map<uint32_t, Data>::const_iterator i = s_dataMap.begin(); i != s_dataMap.end(); ++i)
            if (i->second.status == 'N')
            {
                setHasNewMail(true);
                return;
            }
    }

    if (s_waitingForBodiesToWriteEmailsToDisk)
    {
        for (std::map<uint32_t, Data>::const_iterator i = s_dataMap.begin(); i != s_dataMap.end(); ++i)
            if (i->second.headerOnly != 0)
                return;
        CuiManagersHost::get().finishWritingEmailsToDisk();
    }
}

void CuiPersistentMessageManager::requestMessageBody(uint32_t id) { s_requestMessageBodyList.push_back(id); }

void CuiPersistentMessageManager::deleteMessage(uint32_t id)
{
    s_dataMap.erase(id);
    deleteAttachmentsForId(id);
    checkNewMailStatus(false);
    s_requestMessageDeleteList.push_back(id);
}

void CuiPersistentMessageManager::emptyMail(bool confirmed)
{
    if (!confirmed)
    {
        CuiManagersHost &host = CuiManagersHost::get();
        host.closeEmptyMailConfirmation();                                              // an open box is closed first
        host.showEmptyMailConfirmation(CuiStringIdsPersistentMessage::confirm_empty_mail().localize());
    }
    else
        emptyMailNow();
}

// the box answered; the original compares the box result with 4 (yes) or 1 (ok)
void CuiPersistentMessageManager::onEmptyMailBoxClosed(bool affirmative)
{
    if (affirmative)
        emptyMailNow();
}

// ---- receiving -------------------------------------------------------------------------------------------------------------------------------------------------------------------
void CuiPersistentMessageManager::processData(Data &data)
{
    if (data.headerOnly == 0)
    {
        data.body = StringId::decodeString(data.body);
        if (!data.outOfBand.empty())
        {
            ProsePackageManagerClient::appendAllProsePackages(data.outOfBand, data.body, -1, -1);
            ProsePackageManagerClient::appendAllProsePackages(data.outOfBand, data.subject, -2, -1);

            OutOfBandPackager::OutOfBandBaseVector oobs = OutOfBandPackager::unpack(data.outOfBand, OutOfBandPackager::OT_numTypes, -1);
            Attachments attachments;
            for (OutOfBandPackager::OutOfBandBaseVector::iterator i = oobs.begin(); i != oobs.end(); ++i)
            {
                OutOfBandBase *const oob = *i;
                const int position = oob->getPosition();
                const unsigned char type = oob->getTypeId();
                if (position == -3 && type == OutOfBandPackager::OT_waypointData)
                {
                    AttachmentData *const attachment = new AttachmentData;
                    attachment->set(*oob);
                    attachments.push_back(attachment);
                }
                else if (type == OutOfBandPackager::OT_prosePackage)
                {
                    OutOfBand<ProsePackage> *const prose = dynamic_cast<OutOfBand<ProsePackage> *>(oob);
                    if (prose)
                        delete prose->getObject();
                }
                else if (type == OutOfBandPackager::OT_auctionToken)
                {
                    if (OutOfBand<AuctionToken> *const token = dynamic_cast<OutOfBand<AuctionToken> *>(oob))
                        delete token->getObject();          // the original leaks the payload
                }
                else if (type == OutOfBandPackager::OT_string)
                {
                    if (OutOfBand<std::string> *const text = dynamic_cast<OutOfBand<std::string> *>(oob))
                        delete text->getObject();
                }
                else if (type == OutOfBandPackager::OT_objectAttributes)
                {
                    if (OutOfBand<OutOfBandPackager::AttributeVector> *const attributes = dynamic_cast<OutOfBand<OutOfBandPackager::AttributeVector> *>(oob))
                        delete attributes->getObject();
                }
                delete oob;
            }
            if (attachments.empty())
                deleteAttachmentsForId(data.mailId);
            else
                setAttachments(data.mailId, attachments);
        }
    }
    else if (!data.subject.empty())
    {
        const size_t nullpos = data.subject.find(static_cast<Unicode::unicode_char_t>(0));
        if (nullpos != Unicode::String::npos)
        {
            const Unicode::String tail = data.subject.substr(nullpos + 1);
            data.subject = data.subject.substr(0, nullpos);
            ProsePackageManagerClient::appendAllProsePackages(tail, data.subject, -2, -1);
            Unicode::String sender;
            ProsePackageManagerClient::appendAllProsePackages(tail, sender, -3, -2);
            if (!sender.empty())
            {
                data.senderName = Unicode::wideToNarrow(sender);
                data.game.clear();
                data.galaxy.clear();
            }
        }
    }
}

void CuiPersistentMessageManager::receiveMessage(const Data &data)
{
    CuiManagersHost &host = CuiManagersHost::get();
    std::pair<std::map<uint32_t, Data>::iterator, bool> inserted = s_dataMap.insert(std::make_pair(data.mailId, data));
    Data &entry = inserted.first->second;

    if (!inserted.second)
    {
        if (data.headerOnly == 0)
        {
            entry.headerOnly = 0;
            entry.body = data.body;
            entry.outOfBand = data.outOfBand;
            entry.status = data.status;
            if (entry.status == 'N' || entry.status == 'U')
                entry.status = 'R';
            processData(entry);
            if (host.isProfanityFiltered())
            {
                entry.subject = host.filterText(entry.subject);
                entry.body = host.filterText(entry.body);
            }
            debugPrint("---> CuiPersistentMessageManager received        BODY [%6d] status [%c,%d] [%s]\n", static_cast<int>(data.mailId), data.status, static_cast<int>(data.status),   // the received status (param +0x50), not the stored one
                       Unicode::wideToNarrow(entry.subject).c_str());
            Transceivers::bodyReceived.emitMessage(entry);
            checkNewMailStatus(false);
            s_requestMessageBodyTimer = 0.0f;
            return;
        }
        Warning("CuiPersistentMessageManager received old message [%6d] status [%c,%d] isHeader [%d] [%s]", static_cast<int>(data.mailId), data.status, static_cast<int>(data.status),
                data.headerOnly != 0 ? 1 : 0, Unicode::wideToNarrow(entry.subject).c_str());
        return;
    }

    if (data.headerOnly == 0)
    {
        // a body for a header we do not hold: forget it
        s_dataMap.erase(inserted.first);
        return;
    }

    processData(entry);
    if (host.isProfanityFiltered())
    {
        entry.subject = host.filterText(entry.subject);
        entry.body = host.filterText(entry.body);
    }
    debugPrint("---> CuiPersistentMessageManager received new message [%6d] status [%c,%d] isHeader [%d] [%s]\n", static_cast<int>(data.mailId), entry.status,
               static_cast<int>(entry.status), entry.headerOnly != 0 ? 1 : 0, Unicode::wideToNarrow(entry.subject).c_str());
    Transceivers::headerReceived.emitMessage(entry);

    if (entry.status == 'N')
    {
        setHasNewMail(true);
        if (s_emailSoundTimer <= 0.0f)
        {
            s_emailSoundTimer = cs_newMailSoundInterval;
            host.playNewMailSound();
        }
    }
    if (s_waitingForBodiesToWriteEmailsToDisk)
        requestMessageBody(entry.mailId);
}

// ---- sending -------------------------------------------------------------------------------------------------------------------------------------------------------------------------
void CuiPersistentMessageManager::sendMessage(const std::string &recipient, const Unicode::String &subject, const Unicode::String &body, const Unicode::String &outOfBand)
{
    CuiManagersHost &host = CuiManagersHost::get();
    if (host.isOfflineMode())
    {
        // the offline fake server: the local avatar "sends" the mail to itself, first as a header and then with the body
        Data data = makeDefaultData();
        const ChatAvatarId self = CuiChatManager::getSelfAvatarId();
        data.senderName = self.name;
        data.game = self.game;
        data.galaxy = self.galaxy;
        ++s_sequence;
        data.headerOnly = 1;
        data.mailId = s_sequence;
        data.subject = subject;
        data.timestamp = s_sequence * 10;
        data.status = 'N';
        receiveMessage(data);

        data.headerOnly = 0;
        data.body = body;
        data.outOfBand = outOfBand;
        data.subject = subject;
        data.status = 'R';
        receiveMessage(data);
        return;
    }

    const ChatAvatarId avatar = CuiChatManager::parseAvatarId(recipient);
    ++s_sequence;
    const ChatPersistentMessageToServer msg(s_sequence, avatar, subject, body, outOfBand);
    host.sendNetworkMessage(msg, true);

    const float now = host.getCurrentTimeMs();
    MessageInfo &info = s_messageInfoMap[s_sequence];
    info.name = recipient;
    info.subject = subject;
    info.body = body;
    info.oob = outOfBand;
    info.expireTime = now + cs_expireTimeLimit;

    // forget the entries that have expired
    for (std::map<uint32_t, MessageInfo>::iterator i = s_messageInfoMap.begin(); i != s_messageInfoMap.end();)
    {
        if (now <= i->second.expireTime)
            ++i;
        else
            i = s_messageInfoMap.erase(i);
    }
}

void CuiPersistentMessageManager::sendMessage(const StringVector &recipients, const Unicode::String &subject, const Unicode::String &body, const Unicode::String &outOfBand)
{
    for (StringVector::const_iterator i = recipients.begin(); i != recipients.end(); ++i)
        sendMessage(*i, subject, body, outOfBand);
}

void CuiPersistentMessageManager::sendMessageToMultiple(const std::string &recipients, const Unicode::String &subject, const Unicode::String &body, const Unicode::String &outOfBand)
{
    StringVector sv;
    if (parseRecepientsString(recipients, sv))
        sendMessage(sv, subject, body, outOfBand);
}

bool CuiPersistentMessageManager::parseRecepientsString(const std::string &recepients, StringVector &sv)
{
    sv.clear();
    std::set<std::string> seen;

    size_t position = 0;
    std::string token;
    while (Unicode::getFirstToken(recepients, position, position, token, ";"))
    {
        size_t wordEnd = 0;
        std::string word;
        if (!Unicode::getFirstToken(token, 0, wordEnd, word, " \n\r\t"))
            Warning("CuiPersistentMessageManager bad recipient string [%s]", token.c_str());
        else
        {
            if (_stricmp(word.c_str(), "group") == 0)
            {
                std::vector<std::string> members;
                CuiManagersHost::get().getPlayerGroupMemberNames(members);
                for (std::vector<std::string>::const_iterator m = members.begin(); m != members.end(); ++m)
                {
                    if (seen.insert(Unicode::toLower(*m)).second)       // duplicates are found case insensitively ...
                        sv.push_back(*m);                                // ... but the name is kept as it is
                }
            }
            else
            {
                if (seen.insert(Unicode::toLower(word)).second)                          // only the duplicate test is case insensitive
                    sv.push_back(word);
            }
            if (position == std::string::npos)
                break;
            ++position;
        }
    }
    return !sv.empty();
}

bool CuiPersistentMessageManager::validateRecepientsString(const std::string &targetName)
{
    StringVector sv;
    return parseRecepientsString(targetName, sv);
}

// ---- the composer ----------------------------------------------------------------------------------------------------------------------------------------------------------------------
void CuiPersistentMessageManager::attachObjectToComposeWindow(ClientObject &obj) { Transceivers::attachObject.emitMessage(obj); }

void CuiPersistentMessageManager::startComposingNewMessage(const std::string &recipients, const Unicode::String &subject, const Unicode::String &body, const Unicode::String &oob)
{
    Data data = makeDefaultData();
    data.senderName = recipients;       // "fromCharacterName contains the embedded recipients list"
    data.subject = subject;
    data.body = body;
    data.outOfBand = oob;
    Transceivers::startComposing.emitMessage(data);
}

bool CuiPersistentMessageManager::checkDatapadSaveOk(const WaypointDataBase &wd)
{
    CuiManagersHost &host = CuiManagersHost::get();
    switch (host.checkPlayerDatapadForWaypoint(wd))
    {
    case 1:
        host.createInfoBox(CuiStringIdsPersistentMessage::err_waypoint_matches().localize());
        return false;
    case 2:
        return true;
    default:
        return false;
    }
}

void CuiPersistentMessageManager::startWritingEmailsToDisk()
{
    s_waitingForBodiesToWriteEmailsToDisk = false;
    int missing = 0;
    for (std::map<uint32_t, Data>::const_iterator i = s_dataMap.begin(); i != s_dataMap.end(); ++i)
    {
        if (i->second.headerOnly != 0)
        {
            requestMessageBody(i->second.mailId);
            ++missing;
        }
    }
    if (missing != 0)
    {
        s_waitingForBodiesToWriteEmailsToDisk = true;
        char text[128];
        std::snprintf(text, sizeof(text), "Please wait while %d message bodies are requested.", missing);
        CuiManagersHost::get().printConsole(text);
        return;
    }
    CuiManagersHost::get().finishWritingEmailsToDisk();
}
