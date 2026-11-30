// CuiChatBindings.cpp -- see CuiChatBindings.h.
#include "CuiChatBindings.h"

#include "CommandCppFuncs.h"
#include "CuiChatSystemHost.h"
#include "CuiInstantMessageManager.h"
#include "CuiManagerManager.h"

namespace
{
    typedef bool (*ChatLineFunction)(const Unicode::String &, Unicode::String &);

    // the shared body of the four 257 byte command functions: the local player only; the result text goes to the chat window
    void runChatLineCommand(ChatLineFunction function, const NetworkId &actor, const Unicode::String &params)
    {
        CuiChatSystemHost &host = CuiChatSystemHost::get();
        if (!host.hasPlayer())                                            // Game::getPlayer
            return;
        if (!(host.getPlayerNetworkId() == actor))                        // Object::getNetworkId of the player against the actor
            return;
        Unicode::String result;
        function(params, result);
        if (!result.empty())
            host.printToChat(result);
    }
}

void __cdecl CuiChatBindings::instantMessageTell(const Command &, const NetworkId &actor, const NetworkId &, const Unicode::String &params)
{
    runChatLineCommand(&CuiInstantMessageManager::tell, actor, params);
}

void __cdecl CuiChatBindings::instantMessageTtell(const Command &, const NetworkId &actor, const NetworkId &, const Unicode::String &params)
{
    runChatLineCommand(&CuiInstantMessageManager::targetedTell, actor, params);
}

void __cdecl CuiChatBindings::instantMessageRetell(const Command &, const NetworkId &actor, const NetworkId &, const Unicode::String &params)
{
    runChatLineCommand(&CuiInstantMessageManager::retell, actor, params);
}

void __cdecl CuiChatBindings::instantMessageReply(const Command &, const NetworkId &actor, const NetworkId &, const Unicode::String &params)
{
    runChatLineCommand(&CuiInstantMessageManager::reply, actor, params);
}

void CuiChatBindings::bindManagerManagerSteps()
{
    CuiManagerManager::setHandler(CuiManagerManager::Install, 0x9004c0, [](const CuiManagerManager::StepArgs &) { CuiInstantMessageManager::install(); });
    CuiManagerManager::setHandler(CuiManagerManager::Remove, 0x900930, [](const CuiManagerManager::StepArgs &) { CuiInstantMessageManager::remove(); });
}

void CuiChatBindings::bindCommandFunctions()
{
    CommandCppFuncs::setHandler(0x0048a870, &CuiChatBindings::instantMessageTell);
    CommandCppFuncs::setHandler(0x0048a980, &CuiChatBindings::instantMessageTtell);
    CommandCppFuncs::setHandler(0x0048aa90, &CuiChatBindings::instantMessageRetell);
    CommandCppFuncs::setHandler(0x0048aba0, &CuiChatBindings::instantMessageReply);
}
