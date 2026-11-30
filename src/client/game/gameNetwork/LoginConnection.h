// LoginConnection.h -- the client's connection to the login server: sends the LoginClientId (user name, password, network version) when it opens.
//
#ifndef SWG_CLIENT_GAME_GAMENETWORK_LOGINCONNECTION_H
#define SWG_CLIENT_GAME_GAMENETWORK_LOGINCONNECTION_H

#include "ClientGameNetworkConnection.h"

class LoginConnection : public ClientGameNetworkConnection
{
public:
    LoginConnection(const std::string &remoteAddress, unsigned short remotePort, const NetworkSetupData &setup);
    virtual ~LoginConnection();

    virtual void onConnectionClosed();
    virtual void onConnectionOpened();
    virtual void onConnectionOverflowing(const unsigned int bytesPending);

private:
    LoginConnection(const LoginConnection &);
    LoginConnection &operator=(const LoginConnection &);
};

#endif
