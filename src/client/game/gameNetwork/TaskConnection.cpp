// TaskConnection.cpp -- see TaskConnection.h.
#include "TaskConnection.h"

#include "ByteStream.h"
#include "GameNetworkMessage.h"
#include "NetworkSetupData.h"

TaskConnection::TaskConnection(const std::string &remoteAddress, unsigned short remotePort) : Connection(remoteAddress, remotePort, NetworkSetupData())
{
}

TaskConnection::~TaskConnection() {}

// the original bodies of these three callbacks are a bare return
void TaskConnection::onConnectionClosed() {}
void TaskConnection::onConnectionOpened() {}
void TaskConnection::onReceive(const Archive::ByteStream &) {}

void TaskConnection::send(const GameNetworkMessage &message)
{
    const Archive::ByteStream packed = message.pack();   // the original empties the shared stream and packs into it through AutoByteStream::pack
    Connection::send(packed, true);
}
