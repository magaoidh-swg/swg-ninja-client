// LogMessage.cpp -- see LogMessage.h.
#include "LogMessage.h"

LogMessage::LogMessage()
: GameNetworkMessage("LogMessage"), m_timestamp(0), m_procId(), m_channel(), m_text(), m_unicodeAttach()
{
    addMembers();
}

LogMessage::LogMessage(uint64_t timestamp, std::string const &procId, std::string const &channel, std::string const &text, Unicode::String const &unicodeAttach)
: GameNetworkMessage("LogMessage"), m_timestamp(timestamp), m_procId(procId), m_channel(channel), m_text(text), m_unicodeAttach(unicodeAttach)
{
    addMembers();
}

LogMessage::LogMessage(Archive::ReadIterator &source)
: GameNetworkMessage("LogMessage"), m_timestamp(0), m_procId(), m_channel(), m_text(), m_unicodeAttach()
{
    addMembers();
    unpack(source);
}

LogMessage::LogMessage(LogMessage const &rhs)
: GameNetworkMessage("LogMessage"), m_timestamp(rhs.m_timestamp.get()), m_procId(rhs.m_procId.get()), m_channel(rhs.m_channel.get()),
  m_text(rhs.m_text.get()), m_unicodeAttach(rhs.m_unicodeAttach.get())
{
    addMembers();
}

LogMessage::~LogMessage() {}

LogMessage &LogMessage::operator=(LogMessage const &rhs)
{
    if (this != &rhs)
    {
        m_timestamp.set(rhs.m_timestamp.get());
        m_procId.set(rhs.m_procId.get());
        m_channel.set(rhs.m_channel.get());
        m_text.set(rhs.m_text.get());
        m_unicodeAttach.set(rhs.m_unicodeAttach.get());
    }
    return *this;
}

void LogMessage::addMembers()
{
    addVariable(m_timestamp);
    addVariable(m_procId);
    addVariable(m_channel);
    addVariable(m_text);
    addVariable(m_unicodeAttach);
}
