// ResourceCommandBindings.cpp -- the three command table functions of the resource flow.
//
// CommandCppFuncs::install registers 87 client command functions; the game library cannot link the user interface, so the functions that only forward into it are kept
// as forwarders under their original addresses (CommandCppFuncs.cpp) and bound here, as CuiChatBindings binds the instant message functions.  Unbound, these three --
// the client commands "split" (the radial menu's SPLIT, 48, runs it with the target -- datatables/player/radial_menu.iff), "survey" and "sample" (the survey / sample abilities of the
// toolbar and the command line; their cppHook columns name "survey" / "getSample") -- end in "CommandCppFuncs: command function ... nothing happens".
#include "ScreenHostsInternal.h"

#include "CommandCppFuncs.h"
#include "CuiActionManager.h"
#include "CuiInventoryManager.h"

#include <cstddef>
#include <cstdint>
#include <string>

namespace
{
    // CuiInventoryManager::splitContainer(target); the command, the actor and the parameters are not read
    void __cdecl split(const Command &, const NetworkId &, const NetworkId &target, const Unicode::String &)
    {
        CuiInventoryManager::splitContainer(target);
    }

    // CuiActionManager::performAction("survey", Unicode::String("")).  The answer of performAction is dropped.
    void __cdecl survey(const Command &, const NetworkId &, const NetworkId &, const Unicode::String &)
    {
        CuiActionManager::performAction(std::string("survey"), Unicode::String());
    }

    // the same with "getSample"
    void __cdecl getSample(const Command &, const NetworkId &, const NetworkId &, const Unicode::String &)
    {
        CuiActionManager::performAction(std::string("getSample"), Unicode::String());
    }

    struct Binding
    {
        uint32_t address;
        CommandCppFuncs::Func function;
    };
    const Binding kBindings[] = {
        { 0x00489de0, &split },
        { 0x00489420, &survey },
        { 0x004894b0, &getSample },
    };
    const size_t kBindingCount = sizeof(kBindings) / sizeof(kBindings[0]);

    CommandCppFuncs::Func s_previous[kBindingCount] = {};
    bool s_installed = false;
}

void ScreenHostsInternal::installResourceCommands()
{
    if (s_installed)
        return;
    for (size_t i = 0; i < kBindingCount; ++i)
        s_previous[i] = CommandCppFuncs::setHandler(kBindings[i].address, kBindings[i].function);
    s_installed = true;
}

void ScreenHostsInternal::removeResourceCommands()
{
    if (!s_installed)
        return;
    for (size_t i = 0; i < kBindingCount; ++i)
        if (CommandCppFuncs::getHandler(kBindings[i].address) == kBindings[i].function)
            CommandCppFuncs::setHandler(kBindings[i].address, s_previous[i]);
    s_installed = false;
}

bool ScreenHostsInternal::isResourceCommandsInstalled()
{
    if (!s_installed)
        return false;
    for (size_t i = 0; i < kBindingCount; ++i)
        if (CommandCppFuncs::getHandler(kBindings[i].address) != kBindings[i].function)
            return false;
    return true;
}
