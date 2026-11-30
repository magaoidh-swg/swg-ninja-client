// SharedRemoteDebugServer.h -- sharedRemoteDebugServer: the game client side of RemoteDebug over the SOE network layer.
#ifndef SWG_DIAGNOSTICS_SHAREDREMOTEDEBUGSERVER_H
#define SWG_DIAGNOSTICS_SHAREDREMOTEDEBUGSERVER_H

#include "NetworkConnection.h"

#include <cstdint>
#include <string>

class SharedRemoteDebugServerConnection : public NetworkConnection
{
public:
    SharedRemoteDebugServerConnection(std::string const &remoteAddress, unsigned short remotePort);
    ~SharedRemoteDebugServerConnection() override;

    void onConnectionClosed() override;
    void onConnectionOpened() override;
    virtual void onConnectionOverflowing(unsigned int bytesPending);
    void onReceive(Archive::ByteStream const &message) override;

private:
    SharedRemoteDebugServerConnection(SharedRemoteDebugServerConnection const &);
    SharedRemoteDebugServerConnection &operator=(SharedRemoteDebugServerConnection const &);
    void *m_remotedebugCommandChannel;                                      // +0xc8 (always NULL)
};

class SharedRemoteDebugServer
{
public:
    // the listening Service (a seam: none unless setServiceFactory provides one): created with the NetworkSetupData port / maxConnections, destroyed on remove()
    class ServiceHandle
    {
    public:
        virtual ~ServiceHandle() {}
    };
    typedef ServiceHandle *(*ServiceFactory)(unsigned short port, int maxConnections);
    static void setServiceFactory(ServiceFactory factory);

    static void install();
    static void remove();

    // reconstruction-only
    static bool isInstalled();
    static SharedRemoteDebugServerConnection *getConnection();
    static bool hasService();

private:
    static void open(const char *server, uint16_t port);
    static void close();
    static void send(void *buffer, uint32_t bufferLen);
};

#endif
