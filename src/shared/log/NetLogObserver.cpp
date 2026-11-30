// NetLogObserver.cpp -- see NetLogObserver.h.
#include "NetLogObserver.h"

#include "Clock.h"
#include "ConfigSharedLog.h"
#include "LogManager.h"
#include "LogMessage.h"

#include <cstdlib>

namespace
{
    int64_t (*ms_timeSource)() = nullptr;
    bool     ms_queueSizeRead = false;       // bit 0
    unsigned ms_logNetQueueSize = 0;
    bool     ms_reconnectTimeRead = false;   // bit 0
    uint32_t ms_reconnectTime = 0;

    int64_t timeMs() { return ms_timeSource ? ms_timeSource() : Clock::timeMs(); }
}

void NetLogObserver::setTimeSource(int64_t (*now)()) { ms_timeSource = now; }
void NetLogObserver::resetStatics()
{
    ms_queueSizeRead = false;
    ms_reconnectTimeRead = false;
}

// ----------------------------------------------------------------------------------------------------------------------
// NetLogConnection

NetLogConnection::NetLogConnection(NetLogObserver *owner)
: NetworkConnection(owner->getRemoteAddress(), owner->getRemotePort()), m_owner(owner)
{
}

NetLogConnection::~NetLogConnection()
{
    if (m_owner)
        m_owner->onConnectionDestroyed(this);
    m_owner = nullptr;
}

void NetLogConnection::onConnectionClosed()
{
    if (m_owner)
        m_owner->onConnectionClosed();
}

void NetLogConnection::onConnectionOpened()
{
    if (m_owner)
        m_owner->onConnectionOpened();
}

void NetLogConnection::clearOwner()
{
    m_owner = nullptr;
}

// ----------------------------------------------------------------------------------------------------------------------
// NetLogObserver

void NetLogObserver::install()
{
    LogManager::registerObserverType("net", &NetLogObserver::create);
}

LogObserver *NetLogObserver::create(std::string const &spec)
{
    // "<address>:<port>"
    const size_t pos = spec.find(":");
    if (pos != std::string::npos)
    {
        std::string address = spec.substr(0, pos);
        const unsigned short port = static_cast<unsigned short>(std::atoi(spec.c_str() + pos + 1));
        return new NetLogObserver(address, port);
    }
    return nullptr;
}

NetLogObserver::NetLogObserver(std::string const &remoteAddress, unsigned short remotePort)
: LogObserver(), m_mutex(), m_remoteAddress(remoteAddress), m_remotePort(remotePort), m_connection(nullptr), m_connectionOpen(false), m_connectTime(0),
  m_logMessageQueue1(new std::vector<LogMessage>), m_logMessageQueue2(new std::vector<LogMessage>)
{
}

NetLogObserver::~NetLogObserver()
{
    delete m_logMessageQueue1;
    delete m_logMessageQueue2;
    m_logMessageQueue1 = nullptr;
    m_logMessageQueue2 = nullptr;

    // the observer owns the connection
    if (m_connection)
    {
        m_connection->clearOwner();
        m_connection->setDisconnectReason("NetLogObserver destroyed");
        m_connection->disconnect();   // the (stand-in) network layer frees it afterwards, see NetworkConnection::deleteDisconnected
        m_connection = nullptr;
    }
}

void NetLogObserver::onConnectionOpened()
{
    m_connectionOpen = true;
}

void NetLogObserver::onConnectionClosed()
{
    m_connectionOpen = false;
    if (m_connection)
    {
        m_connection->clearOwner();
        m_connection = nullptr;
    }
}

void NetLogObserver::onConnectionDestroyed(NetLogConnection *connection)
{
    if (m_connection == connection)
        m_connection = nullptr;
}

void NetLogObserver::sendLogMessage(LogMessage const &msg) const
{
    if (m_connection)
    {
        Archive::ByteStream a;
        a.clear();
        msg.pack(a);
        m_connection->send(a, true);
    }
}

void NetLogObserver::log(LogMessage const &msg)
{
    if (!ms_queueSizeRead)
    {
        ms_queueSizeRead = true;
        ms_logNetQueueSize = static_cast<unsigned>(ConfigSharedLog::getLogNetQueueSize());
    }
    if (ms_logNetQueueSize != 0)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        if (m_logMessageQueue1->size() < ms_logNetQueueSize)
            m_logMessageQueue1->push_back(msg);
    }
}

void NetLogObserver::update()
{
    if (!ms_reconnectTimeRead)
    {
        ms_reconnectTimeRead = true;
        ms_reconnectTime = static_cast<uint32_t>(ConfigSharedLog::getLogNetReconnectTimeMs());
    }

    if (m_connection && m_connectionOpen)
    {
        {
            std::lock_guard<std::recursive_mutex> lock(m_mutex);
            std::vector<LogMessage> *q = m_logMessageQueue1;
            m_logMessageQueue1 = m_logMessageQueue2;
            m_logMessageQueue2 = q;
        }

        // send everything that was queued, in order
        for (std::vector<LogMessage>::const_iterator i = m_logMessageQueue2->begin(); i != m_logMessageQueue2->end(); ++i)
            sendLogMessage(*i);
        m_logMessageQueue2->clear();
    }
    else if (ms_reconnectTime < static_cast<uint32_t>(static_cast<uint32_t>(timeMs()) - m_connectTime))
        connect();
}

void NetLogObserver::connect()
{
    if (m_connection)
    {
        m_connection->clearOwner();
        m_connection->setDisconnectReason("About to connect again");
        m_connection->disconnect();
        m_connection = nullptr;
    }

    m_connectTime = static_cast<uint32_t>(timeMs());
    m_connection = new NetLogConnection(this);
}

size_t NetLogObserver::getQueuedMessageCount() const
{
    return m_logMessageQueue1 ? m_logMessageQueue1->size() : 0;
}
