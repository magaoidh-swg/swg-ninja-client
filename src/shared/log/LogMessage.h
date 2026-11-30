// LogMessage.h -- sharedNetworkMessages LogMessage: one log line travelling from LogManager to the observers / over the network.
#ifndef SWG_LOG_LOGMESSAGE_H
#define SWG_LOG_LOGMESSAGE_H

#include "GameNetworkMessage.h"
#include "Unicode.h"
#include "Archive.h"

#include <cstdint>
#include <string>

class LogMessage : public GameNetworkMessage
{
public:
    LogMessage();
    LogMessage(uint64_t timestamp, std::string const &procId, std::string const &channel, std::string const &text, Unicode::String const &unicodeAttach);
    explicit LogMessage(Archive::ReadIterator &source);
    LogMessage(LogMessage const &rhs);
    ~LogMessage() override;
    LogMessage &operator=(LogMessage const &rhs);

    uint64_t              getTimestamp() const { return m_timestamp.get(); }
    std::string const    &getProcId() const { return m_procId.get(); }
    std::string const    &getChannel() const { return m_channel.get(); }
    std::string const    &getText() const { return m_text.get(); }
    Unicode::String const &getUnicodeAttach() const { return m_unicodeAttach.get(); }

private:
    void addMembers();

    Archive::AutoVariable<uint64_t>        m_timestamp;
    Archive::AutoVariable<std::string>     m_procId;
    Archive::AutoVariable<std::string>     m_channel;
    Archive::AutoVariable<std::string>     m_text;
    Archive::AutoVariable<Unicode::String> m_unicodeAttach;
};

#endif
