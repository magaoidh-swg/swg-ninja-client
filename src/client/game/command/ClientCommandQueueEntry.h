// ClientCommandQueueEntry.h -- one command waiting in the client command queue.
//
#ifndef SWG_CLIENT_GAME_COMMAND_CLIENTCOMMANDQUEUEENTRY_H
#define SWG_CLIENT_GAME_COMMAND_CLIENTCOMMANDQUEUEENTRY_H

#include "NetworkId.h"
#include "Unicode.h"

class Command;

class ClientCommandQueueEntry
{
public:
    ClientCommandQueueEntry() : m_command(nullptr), m_targetId(), m_params() {}
    ClientCommandQueueEntry(const Command &command, const NetworkId &targetId, const Unicode::String &params)
        : m_command(&command), m_targetId(targetId), m_params(params) {}

    const Command *m_command;
    NetworkId       m_targetId;
    Unicode::String m_params;
};

#endif
