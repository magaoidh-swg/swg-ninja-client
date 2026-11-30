// CuiSystemMessageManager.cpp -- see CuiSystemMessageManager.h.
#include "CuiSystemMessageManager.h"

#include "GameMessageEnvelope.h"
#include "GameMessages.h"
#include "Message.h"
#include "ProsePackageManagerClient.h"
#include "Receiver.h"
#include "Transceiver.h"
#include "UIManager.h"

#include <type_traits>

namespace
{
    static_assert(std::is_same<UIString, Unicode::String>::value, "UIString and Unicode::String are the same type");

    namespace Transceivers
    {
        MessageDispatch::Transceiver<const CuiSystemMessageManager::Messages::Received::Payload &, CuiSystemMessageManager::Messages::Received> received;
    }

    const char *const cs_chatSystemMessage = "ChatSystemMessage";   // s_ChatSystemMessage_0189B6EC

    // vtable (Receiver + 0): the callback
    class Listener : public MessageDispatch::Receiver
    {
    public:
        Listener() : MessageDispatch::Receiver() { connectToMessage(cs_chatSystemMessage); }
        virtual ~Listener() {}

        virtual void receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
        {
            if (message.isType(cs_chatSystemMessage))
            {
                const GameMessageEnvelope *const envelope = dynamic_cast<const GameMessageEnvelope *>(&message);
                if (!envelope)
                    return;
                Archive::ReadIterator ri = envelope->getReadIterator();
                const ChatSystemMessage msg(ri);
                CuiSystemMessageManager::receiveSystemMessage(msg);
            }
        }
    };

    Listener *s_listener = nullptr;
    bool s_installed = false;
}

CuiSystemMessageManagerData::CuiSystemMessageManagerData(uint32_t flags_, const Unicode::String &msg_, const Unicode::String &oob_)
    : flags(flags_), msg(msg_), oob(oob_), translated()
{
    // UIManager::CreateLocalizedString
    UIManager::UpdateTooltip(msg, translated);
}

void CuiSystemMessageManager::install()
{
    s_listener = new Listener;
    s_installed = true;
}

void CuiSystemMessageManager::remove()
{
    delete s_listener;
    s_listener = nullptr;
    s_installed = false;
}

bool CuiSystemMessageManager::isInstalled() { return s_installed; }
MessageDispatch::Receiver *CuiSystemMessageManager::getReceiver() { return s_listener; }

void CuiSystemMessageManager::receiveSystemMessage(const ChatSystemMessage &msg)
{
    Data data(msg.getFlags(), msg.getMessage(), msg.getOutOfBand());

    if (!msg.getOutOfBand().empty())
        ProsePackageManagerClient::appendAllProsePackages(msg.getOutOfBand(), data.translated, -1, -1);

    Transceivers::received.emitMessage(data);
}

void CuiSystemMessageManager::sendFakeSystemMessage(const Unicode::String &msg, bool chatBoxOnly)
{
    if (!s_installed)
        return;

    const uint8_t flags = chatBoxOnly ? static_cast<uint8_t>(Data::F_chatBoxOnly) : static_cast<uint8_t>(Data::F_personal);
    receiveSystemMessage(ChatSystemMessage(flags, msg, Unicode::String()));
}
