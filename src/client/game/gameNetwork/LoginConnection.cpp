// LoginConnection.cpp -- see LoginConnection.h.  Every member carries the address of the original function it was reconstructed from.
#include "LoginConnection.h"

#include "GameNetwork.h"
#include "GameNetworkExternals.h"
#include "LoginMessages.h"

LoginConnection::LoginConnection(const std::string &remoteAddress, unsigned short remotePort, const NetworkSetupData &setup)
    : ClientGameNetworkConnection(remoteAddress, remotePort, setup)
{
}

LoginConnection::~LoginConnection() {}

void LoginConnection::onConnectionClosed()
{
    ClientGameNetworkConnection::onConnectionClosed();
    emitStatus("LoginConnectionClosed");
}

void LoginConnection::onConnectionOpened()
{
    ClientGameNetworkConnection::onConnectionOpened();

    // LoginClientId(id, key): the version is [SharedNetworkMessages] version, else NetworkVersionId (as in ClientIdMsg)
    const std::string &configured = GameNetworkExternals::hooks().config.networkVersion;
    const LoginClientId message(GameNetwork::getUserName(), GameNetwork::getUserPassword(), configured.empty() ? std::string(kNetworkVersionId) : configured);
    send(message, true);

    emitStatus("LoginConnectionOpened");
}

void LoginConnection::onConnectionOverflowing(const unsigned int bytesPending)
{
    ClientGameNetworkConnection::onConnectionOverflowing(bytesPending);
}
