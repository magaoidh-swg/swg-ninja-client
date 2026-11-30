// CuiLoginNetwork.cpp -- see CuiLoginNetwork.h.
#include "CuiLoginNetwork.h"

#include "ByteStream.h"
#include "ClientLoginMessages.h"
#include "GameMessageEnvelope.h"
#include "GameNetwork.h"
#include "Log.h"
#include "LoginMessages.h"
#include "Receiver.h"

namespace
{
    // the password is overwritten before it is released: GameNetwork keeps the only copy.  As in the original it lives for the session: the
    // avatar selection reconnects to the login server with it after a disconnect (a session id replaces it only when the launcher gave one), so it is
    // wiped at shutdown, not when LoginClientId has gone out
    void wipeStoredPassword()
    {
        if (!GameNetwork::isInstalled())
            return;
        const size_t length = GameNetwork::getUserPassword().size();
        GameNetwork::setUserPassword(std::string(length, '\0'));
        GameNetwork::setUserPassword(std::string());
    }
}

// The receiver of the two messages the screens' network layer reacts to itself: "LoginConnectionOpened" (LoginClientId went out) and the
// server's "ErrorMessage" (logged and handed to onErrorText when set; the box the user sees is CuiManager's NetworkStatusManager, a fatal one is
// GameNetwork::Listener's)
class CuiLoginNetwork::Listener : public MessageDispatch::Receiver
{
public:
    explicit Listener(CuiLoginNetwork &owner) : MessageDispatch::Receiver(), m_owner(owner)
    {
        connectToMessage("LoginConnectionOpened");
        connectToMessage("ErrorMessage");
    }
    virtual void receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
    {
        if (message.isType("LoginConnectionOpened"))
        {
            return;
        }
        const GameMessageEnvelope *const envelope = dynamic_cast<const GameMessageEnvelope *>(&message);
        if (!envelope)
            return;
        try
        {
            Archive::ReadIterator ri = envelope->getReadIterator();
            const ErrorMessage error(ri);
            Log::write("CuiLoginNetwork: the server sent ErrorMessage \"%s\"", error.getErrorName().c_str());
            if (m_owner.onErrorText)
                m_owner.onErrorText(error.getDescription().empty() ? error.getErrorName() : error.getDescription());
        }
        catch (const Archive::ReadException &)
        {
        }
    }

private:
    CuiLoginNetwork &m_owner;
};

CuiLoginNetwork::CuiLoginNetwork(const ConfigFile &) : m_listener(new Listener(*this)) {}

CuiLoginNetwork::~CuiLoginNetwork()
{
    shutdown();
}

void CuiLoginNetwork::setUserName(const std::string &name)
{
    GameNetwork::setUserName(name);
}

void CuiLoginNetwork::setPassword(const std::string &password)
{
    GameNetwork::setUserPassword(password);
}

std::string CuiLoginNetwork::getUserName() const
{
    return GameNetwork::getUserName();
}

void CuiLoginNetwork::connectLoginServer(const std::string &host, unsigned short port)
{
    Log::write("CuiLoginNetwork: connecting to the login server %s:%d", host.c_str(), static_cast<int>(port));
    GameNetwork::connectLoginServer(host, port);
}

void CuiLoginNetwork::disconnectLoginServer()
{
    GameNetwork::disconnectLoginServer();
}

void CuiLoginNetwork::disconnectConnectionServer()
{
    GameNetwork::disconnectConnectionServer();
}

bool CuiLoginNetwork::hasLoginServerConnection() const
{
    return GameNetwork::isConnectedToLoginServer();
}

bool CuiLoginNetwork::isConnectedToConnectionServer() const
{
    return GameNetwork::isConnectedToConnectionServer();
}

void CuiLoginNetwork::connectConnectionServer(const std::string &address, unsigned short port, const std::string &clusterName)
{
    GameNetwork::connectConnectionServer(address, port, clusterName);
}

void CuiLoginNetwork::send(const GameNetworkMessage &message, bool reliable)
{
    if (message.getCmdName() == "DeleteCharacterMessage")
        GameNetwork::sendToLoginServer(message, reliable);
    else
        GameNetwork::send(message, reliable);                                        // warns when there is no connection server connection
}

void CuiLoginNetwork::shutdown()
{
    if (!GameNetwork::isInstalled())
        return;
    GameNetwork::disconnectLoginServer();
    GameNetwork::disconnectConnectionServer();
    wipeStoredPassword();
}
