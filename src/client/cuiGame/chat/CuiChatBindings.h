// CuiChatBindings.h -- binds the instant message manager and the chat room manager listener into the places of the client that call them.
//
#ifndef SWG_CLIENT_CUIGAME_CHAT_CUICHATBINDINGS_H
#define SWG_CLIENT_CUIGAME_CHAT_CUICHATBINDINGS_H

#include "NetworkId.h"
#include "Unicode.h"

class Command;

namespace CuiChatBindings
{
    void bindManagerManagerSteps();           // install / remove
    void bindCommandFunctions();

    // the four command functions (also reachable through the table of CommandCppFuncs once bound)
    void __cdecl instantMessageTell(const Command &command, const NetworkId &actor, const NetworkId &target, const Unicode::String &params);
    void __cdecl instantMessageTtell(const Command &command, const NetworkId &actor, const NetworkId &target, const Unicode::String &params);
    void __cdecl instantMessageRetell(const Command &command, const NetworkId &actor, const NetworkId &target, const Unicode::String &params);
    void __cdecl instantMessageReply(const Command &command, const NetworkId &actor, const NetworkId &target, const Unicode::String &params);
}

#endif
