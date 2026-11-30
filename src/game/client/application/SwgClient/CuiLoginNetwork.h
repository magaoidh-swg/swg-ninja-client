// CuiLoginNetwork.h -- the part of GameNetwork the SwgCui login screens use, over the reconstructed GameNetwork.
//
// The credentials the user typed are held by GameNetwork until the LoginConnection has sent LoginClientId; they are never logged.
#ifndef SWG_SWGCLIENT_CUILOGINNETWORK_H
#define SWG_SWGCLIENT_CUILOGINNETWORK_H

#include "GameNetworkMessage.h"

#include <functional>
#include <memory>
#include <string>

class ConfigFile;

class CuiLoginNetwork
{
public:
    explicit CuiLoginNetwork(const ConfigFile &config);
    ~CuiLoginNetwork();

    void setUserName(const std::string &name);
    void setPassword(const std::string &password);
    std::string getUserName() const;
    void connectLoginServer(const std::string &host, unsigned short port);
    void disconnectLoginServer();
    void disconnectConnectionServer();
    bool hasLoginServerConnection() const;
    bool isConnectedToConnectionServer() const;
    void connectConnectionServer(const std::string &address, unsigned short port, const std::string &clusterName);
    void send(const GameNetworkMessage &message, bool reliable);                       // DeleteCharacterMessage goes to the login server
    void shutdown();                                                                   // both connections end

    // called with a sanitized text when something goes wrong the user should see (an ErrorMessage of a server)
    std::function<void(const std::string &text)> onErrorText;

private:
    class Listener;
    std::unique_ptr<Listener> m_listener;
};

#endif
