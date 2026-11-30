// TaskConnection.h -- the connection to the task (customer service / patch status) server that GameNetwork opens when [ClientGame] taskConnectionAddress and
// taskConnectionPort are configured.  Nothing is received on it; GameNetwork::sendTaskCommand sends one command message reliably.
//
#ifndef SWG_CLIENT_GAME_GAMENETWORK_TASKCONNECTION_H
#define SWG_CLIENT_GAME_GAMENETWORK_TASKCONNECTION_H

#include "Connection.h"

#include <string>

class GameNetworkMessage;

class TaskConnection : public Connection
{
public:
    TaskConnection(const std::string &remoteAddress, unsigned short remotePort);
    virtual ~TaskConnection();

    virtual void onConnectionClosed();                      // slot 4 (empty)
    virtual void onConnectionOpened();                      // slot 5 (empty)
    virtual void onReceive(const Archive::ByteStream &bs);  // slot 10 (empty)
    using Connection::onConnectionClosed;
    using Connection::onConnectionOpened;
    using Connection::send;
    virtual void send(const GameNetworkMessage &message);   // slot 13 (always reliable)

private:
    TaskConnection(const TaskConnection &);
    TaskConnection &operator=(const TaskConnection &);
};

#endif
