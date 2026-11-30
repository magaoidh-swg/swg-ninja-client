// NetworkConnection.cpp -- see NetworkConnection.h (seam).
#include "NetworkConnection.h"

#include "Report.h"

#include <algorithm>
#include <vector>

namespace
{
    NetworkConnection::BackendFactory ms_factory = nullptr;
    bool ms_warnedUnimplemented = false;
    std::vector<NetworkConnection *> ms_disconnected;
}

void NetworkConnection::deleteDisconnected()
{
    std::vector<NetworkConnection *> doomed;
    doomed.swap(ms_disconnected);
    for (size_t i = 0; i < doomed.size(); ++i)
    {
        doomed[i]->m_disposable = false;
        delete doomed[i];
    }
}
size_t NetworkConnection::getNumberOfDisconnected() { return ms_disconnected.size(); }

void NetworkConnection::setBackendFactory(BackendFactory factory) { ms_factory = factory; }
bool NetworkConnection::hasBackendFactory() { return ms_factory != nullptr; }

NetworkConnection::NetworkConnection(std::string const &remoteAddress, unsigned short remotePort)
: m_remoteAddress(remoteAddress), m_remotePort(remotePort), m_disconnectReason(), m_open(false), m_disposable(false), m_backend(nullptr)
{
    if (ms_factory)
        m_backend = ms_factory(this, remoteAddress, remotePort);
    else if (!ms_warnedUnimplemented)
    {
        ms_warnedUnimplemented = true;
        Report::setFlags(Report::RF_log);
        Report::printf("UNIMPLEMENTED: sharedNetwork Connection transport (NetworkConnection seam has no backend); no diagnostics connection will open\n");
    }
}

NetworkConnection::~NetworkConnection()
{
    if (m_disposable)
        ms_disconnected.erase(std::remove(ms_disconnected.begin(), ms_disconnected.end(), this), ms_disconnected.end());
    delete m_backend;
    m_backend = nullptr;
}

void NetworkConnection::send(Archive::ByteStream const &message, bool reliable)
{
    if (m_backend)
        m_backend->send(message, reliable);
}

void NetworkConnection::setDisconnectReason(char const *reason)
{
    m_disconnectReason = reason ? reason : "";
}

void NetworkConnection::disconnect()
{
    if (m_backend)
        m_backend->disconnect(m_disconnectReason.c_str());
    m_open = false;
    if (!m_disposable)
    {
        m_disposable = true;
        ms_disconnected.push_back(this);
    }
}

void NetworkConnection::backendOpened()
{
    m_open = true;
    onConnectionOpened();
}

void NetworkConnection::backendClosed()
{
    m_open = false;
    if (!m_disposable)
    {
        m_disposable = true;
        ms_disconnected.push_back(this);
    }
    onConnectionClosed();   // may delete this (SharedRemoteDebugServer::close does): touch nothing afterwards
}

void NetworkConnection::backendReceived(Archive::ByteStream const &message)
{
    onReceive(message);
}
