// SharedRemoteDebugServer.cpp -- see SharedRemoteDebugServer.h.
#include "SharedRemoteDebugServer.h"

#include "ConfigSharedFoundation.h"
#include "RemoteDebug.h"
#include "Report.h"

namespace
{
    bool ms_installed = false;
    SharedRemoteDebugServerConnection *ms_connection = nullptr;
    SharedRemoteDebugServer::ServiceHandle *ms_serviceHandle = nullptr;
    SharedRemoteDebugServer::ServiceFactory ms_serviceFactory = nullptr;
    bool ms_warnedService = false;
}

// ----------------------------------------------------------------------------------------------------------------------
// SharedRemoteDebugServerConnection

SharedRemoteDebugServerConnection::SharedRemoteDebugServerConnection(std::string const &remoteAddress, unsigned short remotePort)
: NetworkConnection(remoteAddress, remotePort), m_remotedebugCommandChannel(nullptr)
{
}

SharedRemoteDebugServerConnection::~SharedRemoteDebugServerConnection() {}

void SharedRemoteDebugServerConnection::onConnectionClosed()
{
    RemoteDebugServer::close();
}

void SharedRemoteDebugServerConnection::onConnectionOpened()
{
    RemoteDebugServer::isReady();
}

void SharedRemoteDebugServerConnection::onConnectionOverflowing(unsigned int) {}

void SharedRemoteDebugServerConnection::onReceive(Archive::ByteStream const &message)
{
    RemoteDebugServer::receive(message.getBuffer(), static_cast<uint32_t>(message.getSize()));
}

// ----------------------------------------------------------------------------------------------------------------------
// SharedRemoteDebugServer

void SharedRemoteDebugServer::setServiceFactory(ServiceFactory factory) { ms_serviceFactory = factory; }

void SharedRemoteDebugServer::install()
{
    ms_serviceHandle = nullptr;
    ms_connection = nullptr;

    if (!ConfigSharedFoundation::getUseRemoteDebug())
        return;

    // NetworkSetupData: port from ConfigSharedFoundation, 5 connections
    const unsigned short port = static_cast<unsigned short>(ConfigSharedFoundation::getDefaultRemoteDebugPort());
    if (ms_serviceFactory)
        ms_serviceHandle = ms_serviceFactory(port, 5);
    else if (!ms_warnedService)
    {
        ms_warnedService = true;
        Report::setFlags(Report::RF_log);
        Report::printf("UNIMPLEMENTED: sharedNetwork Service (SharedRemoteDebugServer listens on no port)\n");
    }

    // even though this is the game client it is a remote debug *server*: it sends data to the viewer application
    RemoteDebugServer::install(nullptr, &SharedRemoteDebugServer::open, &SharedRemoteDebugServer::close, &SharedRemoteDebugServer::send, nullptr);

    ms_installed = true;

    // try the viewer on this machine
    RemoteDebugServer::open("127.0.0.1", 4444);
}

void SharedRemoteDebugServer::remove()
{
    if (ms_installed)
    {
        close();
        delete ms_serviceHandle;
        ms_serviceHandle = nullptr;
        delete ms_connection;
        ms_connection = nullptr;
        RemoteDebugServer::remove();
        ms_installed = false;
    }
}

void SharedRemoteDebugServer::open(const char *server, uint16_t port)
{
    ms_connection = new SharedRemoteDebugServerConnection(std::string(server), port);
}

void SharedRemoteDebugServer::close()
{
    delete ms_connection;
    ms_connection = nullptr;
}

void SharedRemoteDebugServer::send(void *buffer, uint32_t bufferLen)
{
    // DEVIATION: the original calls the connection's send with no null check, so a send before open() (or
    // after close()) dereferences null there. The send is skipped here instead; the observable result for a
    // connected server is identical. Listed tech debt.
    if (ms_connection)
    {
        // every packet is its own unreliable datagram
        ms_connection->send(Archive::ByteStream(static_cast<const uint8_t *>(buffer), bufferLen), false);
    }
}

bool SharedRemoteDebugServer::isInstalled() { return ms_installed; }
SharedRemoteDebugServerConnection *SharedRemoteDebugServer::getConnection() { return ms_connection; }
bool SharedRemoteDebugServer::hasService() { return ms_serviceHandle != nullptr; }
