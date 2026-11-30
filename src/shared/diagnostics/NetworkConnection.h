// NetworkConnection.h -- SEAM standing in for sharedNetwork's Connection base class.
#ifndef SWG_DIAGNOSTICS_NETWORKCONNECTION_H
#define SWG_DIAGNOSTICS_NETWORKCONNECTION_H

#include "ByteStream.h"

#include <cstddef>
#include <string>

class NetworkConnection
{
public:
    // One live transport per NetworkConnection (created by the factory, owned by the connection).
    class Backend
    {
    public:
        virtual ~Backend() {}
        virtual void send(Archive::ByteStream const &message, bool reliable) = 0;
        virtual void disconnect(char const *reason) = 0;
    };
    typedef Backend *(*BackendFactory)(NetworkConnection *owner, std::string const &remoteAddress, unsigned short remotePort);

    static void setBackendFactory(BackendFactory factory);   // nullptr -> no transport (UNIMPLEMENTED)
    static bool hasBackendFactory();
    // The real Connection frees itself once it is disconnected/closed (the network layer deletes it on its next pass); the stand-in keeps the same
    // contract: a disconnected or closed connection is queued here and deleted by deleteDisconnected() (call it from the network pump).
    static void deleteDisconnected();
    static size_t getNumberOfDisconnected();

    NetworkConnection(std::string const &remoteAddress, unsigned short remotePort);
    virtual ~NetworkConnection();

    virtual void onConnectionClosed() {}
    virtual void onConnectionOpened() {}
    virtual void onReceive(Archive::ByteStream const &message) { (void)message; }

    void send(Archive::ByteStream const &message, bool reliable);
    void disconnect();
    void setDisconnectReason(char const *reason);

    std::string const &getRemoteAddress() const { return m_remoteAddress; }
    unsigned short     getRemotePort() const { return m_remotePort; }
    bool               isOpen() const { return m_open; }

    // called by a transport backend
    void backendOpened();
    void backendClosed();
    void backendReceived(Archive::ByteStream const &message);

private:
    NetworkConnection(NetworkConnection const &);
    NetworkConnection &operator=(NetworkConnection const &);

    std::string    m_remoteAddress;
    unsigned short m_remotePort;
    std::string    m_disconnectReason;
    bool           m_open;
    bool           m_disposable;
    Backend       *m_backend;
};

#endif
