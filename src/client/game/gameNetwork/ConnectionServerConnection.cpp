// ConnectionServerConnection.cpp -- see ConnectionServerConnection.h.
#include "ConnectionServerConnection.h"

#include "ByteStream.h"
#include "Fatal.h"
#include "GameNetwork.h"
#include "GameNetworkExternals.h"
#include "GameNetworkMessage.h"
#include "ClientLoginMessages.h"
#include "LogManager.h"
#include "LoginMessages.h"

#include <utility>

namespace
{
    // the LagReport message: GenericValueTypeMessage<std::pair<int, int>> "LagReport" (connection server lag, game server lag)
    typedef GenericValueTypeMessage<std::pair<int32_t, int32_t> > LagReportMessage;

    int &lagReportThreshold() { static int v = 0; return v; }
    bool &thresholdRead() { static bool v = false; return v; }

    std::string networkVersion()
    {
        const std::string &configured = GameNetworkExternals::hooks().config.networkVersion;
        return configured.empty() ? std::string(kNetworkVersionId) : configured;   // [SharedNetworkMessages] version, else NetworkVersionId
    }
}

ConnectionServerConnection::ConnectionServerConnection(const std::string &remoteAddress, unsigned short remotePort, const NetworkSetupData &setup)
    : ClientGameNetworkConnection(remoteAddress, remotePort, setup),
      m_lastLagRequest(0),
      m_connectionServerLag(0),
      m_gameServerLag(0),
      m_lagRequestDelay(GameNetworkExternals::hooks().config.lagRequestDelay),
      m_connectionServerOutstanding(false),
      m_gameServerOutstanding(false)
{
}

ConnectionServerConnection::~ConnectionServerConnection() {}

void ConnectionServerConnection::onConnectionClosed()
{
    ClientGameNetworkConnection::onConnectionClosed();
    emitStatus("ConnectionServerConnectionClosed");
}

void ConnectionServerConnection::onConnectionOpened()
{
    ClientGameNetworkConnection::onConnectionOpened();

    // ClientIdMsg(login token, token length, gameBitsToClear)
    Archive::ByteStream token;
    const uint16_t length = GameNetwork::getLoginTokenLength();
    if (length > 0 && GameNetwork::getLoginToken())
        token.put(GameNetwork::getLoginToken(), length);
    const ClientIdMsg message(static_cast<uint32_t>(GameNetworkExternals::hooks().config.gameBitsToClear), token, networkVersion());
    send(message, true);

    emitStatus("ConnectionServerConnectionOpened");
    probeLag();
}

void ConnectionServerConnection::onConnectionOverflowing(const unsigned int bytesPending)
{
    ClientGameNetworkConnection::onConnectionOverflowing(bytesPending);
}

void ConnectionServerConnection::onReceive(const Archive::ByteStream &bs)
{
    uint16_t memberCount = 0;
    uint32_t type = 0;
    if (GameNetworkMessage::peekHeader(bs.getBuffer(), bs.getSize(), memberCount, type))
    {
        static const uint32_t connectionServerLagResponse = GameNetworkMessage::calculateType("ConnectionServerLagResponse");
        static const uint32_t gameServerLagResponse = GameNetworkMessage::calculateType("GameServerLagResponse");
        static const uint32_t lagRequest = GameNetworkMessage::calculateType("LagRequest");
        if (type == connectionServerLagResponse)
        {
            markConsumedByConnection("ConnectionServerConnection::onReceive (the connection server lag answer)");
            m_connectionServerOutstanding = false;
            m_connectionServerLag = static_cast<int>(now() - m_lastLagRequest);
            sendLagReport();
        }
        else if (type == gameServerLagResponse)
        {
            markConsumedByConnection("ConnectionServerConnection::onReceive (the game server lag answer)");
            m_gameServerOutstanding = false;
            m_gameServerLag = static_cast<int>(now() - m_lastLagRequest);
            sendLagReport();
        }
        else if (type == lagRequest)
        {
            markConsumedByConnection("ConnectionServerConnection::onReceive (the server's lag request)");
            if (GameNetworkExternals::hooks().config.lagRequestDelay == 0 && !m_connectionServerOutstanding && !m_gameServerOutstanding)
                m_lagRequestDelay = 1;
        }
    }
    ClientGameNetworkConnection::onReceive(bs);
}

void ConnectionServerConnection::sendLagReport()
{
    if (m_gameServerOutstanding || m_connectionServerOutstanding)
        return;

    const LagReportMessage report("LagReport", std::make_pair(static_cast<int32_t>(m_connectionServerLag), static_cast<int32_t>(m_gameServerLag)));
    send(report, true);
    m_lagRequestDelay = GameNetworkExternals::hooks().config.lagRequestDelay;

    int &threshold = lagReportThreshold();
    if (!thresholdRead())
    {
        threshold = GameNetworkExternals::hooks().config.lagReportThreshold;
        thresholdRead() = true;
    }
    if (threshold > 0 && (threshold < m_gameServerLag || threshold < m_connectionServerLag))
    {
        // LOG("Network", (...)): LogManager::setArgs("Network") + LogManager::log with the format below (no newline)
        LogManager::setArgs(std::string("Network"));
        LogManager::log("Lag Report: ConnectionServer(%s)=%d, GameServer=%d", getRemoteAddress().c_str(), m_connectionServerLag, m_gameServerLag);
    }
}

void ConnectionServerConnection::probeLag()
{
    if (m_connectionServerOutstanding || m_gameServerOutstanding || m_lagRequestDelay <= 0)
        return;

    const int elapsed = static_cast<int>(now() - m_lastLagRequest);
    if (m_lagRequestDelay < elapsed)
    {
        m_lastLagRequest = now();
        const GameNetworkMessage request("LagRequest");
        m_lagRequestDelay = GameNetworkExternals::hooks().config.lagRequestDelay;
        send(request, true);
    }
}

void ConnectionServerConnection::resetLagReportThresholdForTesting()
{
    thresholdRead() = false;
}
