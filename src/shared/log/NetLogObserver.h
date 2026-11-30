// NetLogObserver.h / NetLogConnection -- sharedLog "net:<address>:<port>" log target: forwards every LogMessage to a remote log collector.
#ifndef SWG_LOG_NETLOGOBSERVER_H
#define SWG_LOG_NETLOGOBSERVER_H

#include "LogObserver.h"
#include "NetworkConnection.h"

#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

class LogMessage;
class NetLogObserver;

class NetLogConnection : public NetworkConnection
{
public:
    explicit NetLogConnection(NetLogObserver *owner);
    ~NetLogConnection() override;

    void onConnectionClosed() override;
    void onConnectionOpened() override;
    void clearOwner();

private:
    NetLogObserver *m_owner;                                // +0xc8
};

class NetLogObserver : public LogObserver
{
public:
    static void install();
    static LogObserver *create(std::string const &spec);

    NetLogObserver(std::string const &remoteAddress, unsigned short remotePort);
    ~NetLogObserver() override;

    void log(LogMessage const &msg) override;
    void update() override;
    virtual void onConnectionOpened();
    virtual void onConnectionClosed();
    virtual void onConnectionDestroyed(NetLogConnection *connection);

    std::string const &getRemoteAddress() const { return m_remoteAddress; }
    unsigned short     getRemotePort() const { return m_remotePort; }

    // reconstruction-only
    static void setTimeSource(int64_t (*timeMs)());          // replaces Clock::timeMs (tests); nullptr -> Clock
    static void resetStatics();                              // forget the once-read queue size / reconnect delay
    size_t getQueuedMessageCount() const;
    bool   hasConnection() const { return m_connection != nullptr; }
    bool   isConnectionOpen() const { return m_connectionOpen; }

private:
    NetLogObserver(NetLogObserver const &);
    NetLogObserver &operator=(NetLogObserver const &);

    void connect();
    void sendLogMessage(LogMessage const &msg) const;

    std::recursive_mutex        m_mutex;
    std::string                 m_remoteAddress;
    unsigned short              m_remotePort;
    NetLogConnection           *m_connection;
    bool                        m_connectionOpen;
    uint32_t                    m_connectTime;
    std::vector<LogMessage>    *m_logMessageQueue1;
    std::vector<LogMessage>    *m_logMessageQueue2;
};

#endif
