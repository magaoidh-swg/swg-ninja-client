// ChatMessages.cpp -- see ChatMessages.h. Only ChatPersistentMessageToServer needs out-of-line code.
#include "ChatMessages.h"

// the message text member is initialised with substr(0, 4000) of the parameter (basic_string::substr
// called with n = 4000); everything else is copied verbatim.
ChatPersistentMessageToServer::ChatPersistentMessageToServer(uint32_t sequence, const ChatAvatarId &to, const std::u16string &subject,
                                                             const std::u16string &message, const std::u16string &outOfBand)
    : GameNetworkMessage(kMessageName),
      m_message(message.substr(0, MAX_MESSAGE_SIZE)),
      m_outOfBand(outOfBand),
      m_sequence(sequence),
      m_subject(subject),
      m_toCharacterName(to)
{
    init();
}
