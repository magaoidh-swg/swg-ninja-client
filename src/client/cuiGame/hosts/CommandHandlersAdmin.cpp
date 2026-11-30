// CommandHandlersAdmin.cpp -- the customer service / debug client commands of CommandHandlers.h: every one of them starts with the ClientGame administrator switch
// (ConfigClientGame, [ClientGame] 0fd345d9, default off) and does nothing without it.  Most of them hand a "/remote ..." line to the command parser through
// CuiMessageQueueManager::executeCommandByString (convertPlus true), the remote command console of the server.  A missing target is
// silently ignored (no warning); hideMe prints nothing and only accepts the four words true / 1 / false / 0.
#include "CommandHandlers.h"

#include "CachedNetworkId.h"
#include "ClientCommandQueue.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "CreatureObject.h"
#include "CuiActionManager.h"
#include "CuiMessageQueueManager.h"
#include "CuiPreferences.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "PlayerObject.h"
#include "ShipObject.h"
#include "UnicodeUtils.h"

#include <string>

namespace
{
    const char *const cs_editBiography = "editBiography";

    bool adminEnabled() { return CommandHandlers::services().isAdminEnabled && CommandHandlers::services().isAdminEnabled(); }

    bool hasTarget(const NetworkId &target) { return target != NetworkId::cms_invalid; }

    // CuiMessageQueueManager::executeCommandByString(commands, true)
    void remote(const std::string &commandLine) { CuiMessageQueueManager::executeCommandByString(commandLine, true); }

    // a narrow text line in the chat window
    void printToChat(const char *text) { CommandCppFuncs::services().printToChat(Unicode::narrowToWide(text)); }
}

namespace CommandHandlers
{
    void __cdecl setScale(const Command &, const NetworkId &, const NetworkId &target, const Unicode::String &params)
    {
        if (adminEnabled() && hasTarget(target))
            remote("/remote object scalesize " + target.getValueString() + " " + Unicode::wideToNarrow(params));
    }

    void __cdecl setYaw(const Command &, const NetworkId &, const NetworkId &target, const Unicode::String &params)
    {
        if (adminEnabled() && hasTarget(target))
            remote("/remote object rotate " + target.getValueString() + " " + Unicode::wideToNarrow(params) + " 0 0");
    }

    // hideMe <true | 1 | false | 0> hides or shows the client's character (the piloted ship when it pilots one)
    void __cdecl hideMe(const Command &, const NetworkId &, const NetworkId &, const Unicode::String &params)
    {
        if (!adminEnabled())
            return;
        const std::string narrow = Unicode::wideToNarrow(params);
        if (narrow != "true" && narrow != "1" && narrow != "false" && narrow != "0")
            return;
        CreatureObject *const player = CommandCppFuncs::services().getPlayerCreature();  // Game::getPlayerCreature
        Object *actor = player ? player->getPilotedShip() : nullptr;                      // Game::getPlayerPilotedShip
        if (!actor)
            actor = ClientObjectExternals::hooks().getPlayer();                          // Game::getPlayer
        if (actor)
            remote("/remote object hide " + actor->getNetworkId().getValueString() + " " + narrow);
    }

    void __cdecl reloadAdminTable(const Command &, const NetworkId &, const NetworkId &, const Unicode::String &)
    {
        if (adminEnabled())
            remote("/remote server reloadAdminTable");
    }

    void __cdecl skills(const Command &, const NetworkId &, const NetworkId &target, const Unicode::String &)
    {
        if (adminEnabled() && hasTarget(target))
            remote("/remote skill getSkillList " + target.getValueString());
    }

    void __cdecl spawn(const Command &, const NetworkId &, const NetworkId &, const Unicode::String &params)
    {
        if (adminEnabled())
            remote("/remote object spawn " + Unicode::wideToNarrow(params));
    }

    void __cdecl destroy(const Command &, const NetworkId &, const NetworkId &target, const Unicode::String &)
    {
        if (adminEnabled() && hasTarget(target))
            remote("/remote object destroy " + target.getValueString());
    }

    // the bank / the inventory / the datapad of the target creature (or of the pilot of the target ship) is opened with the server command
    // "openContainer" on the container's id
    void __cdecl editBank(const Command &, const NetworkId &, const NetworkId &target, const Unicode::String &)
    {
        if (!adminEnabled() || !hasTarget(target))
            return;
        CreatureObject *const creature = getCreatureOrPilot(target);
        if (!creature)
            return;
        if (ClientObject *const bank = creature->getBank())
            ClientCommandQueue::enqueueCommand(std::string("openContainer"), bank->getNetworkId(), Unicode::String());
    }

    void __cdecl editInventory(const Command &, const NetworkId &, const NetworkId &target, const Unicode::String &)
    {
        if (!adminEnabled() || !hasTarget(target))
            return;
        CreatureObject *const creature = getCreatureOrPilot(target);
        if (!creature)
            return;
        if (ClientObject *const inventory = creature->getInventory())
            ClientCommandQueue::enqueueCommand(std::string("openContainer"), inventory->getNetworkId(), Unicode::String());
    }

    void __cdecl editDatapad(const Command &, const NetworkId &, const NetworkId &target, const Unicode::String &)
    {
        if (!adminEnabled() || !hasTarget(target))
            return;
        CreatureObject *const creature = getCreatureOrPilot(target);
        if (!creature)
            return;
        if (ClientObject *const datapad = creature->getDatapad())
            ClientCommandQueue::enqueueCommand(std::string("openContainer"), datapad->getNetworkId(), Unicode::String());
    }

    // no check of the target: an invalid one is the id "0"
    void __cdecl examineObjVars(const Command &, const NetworkId &, const NetworkId &target, const Unicode::String &params)
    {
        if (adminEnabled())
            remote("/remote objvar list " + target.getValueString() + " " + Unicode::wideToNarrow(params));
    }

    // the target must be a creature
    void __cdecl renamePlayer(const Command &, const NetworkId &, const NetworkId &target, const Unicode::String &params)
    {
        if (!adminEnabled() || !hasTarget(target))
            return;
        if (!dynamic_cast<CreatureObject *>(NetworkIdManager::getObjectById(target)))
            return;
        remote("/remote object renamePlayer " + target.getValueString() + " " + Unicode::wideToNarrow(params));
    }

    // shownetworkids <0 | 1 | ...>
    void __cdecl shownetworkids(const Command &, const NetworkId &, const NetworkId &, const Unicode::String &params)
    {
        if (!adminEnabled())
            return;
        size_t pos = 0;
        CuiPreferences::setDrawNetworkIds(nextIntParm(params, pos));
    }

    void __cdecl debugexamine(const Command &, const NetworkId &, const NetworkId &, const Unicode::String &params)
    {
        if (adminEnabled())
            remote("/ui debugexamine " + Unicode::wideToNarrow(params));
    }

    void __cdecl unload(const Command &, const NetworkId &, const NetworkId &target, const Unicode::String &)
    {
        if (adminEnabled() && hasTarget(target))
            remote("/remote object unload " + target.getValueString());
    }

    // editBiography [target id | id as text]: asks for the biography of a player character and lets the biography window edit it
    void __cdecl editBiography(const Command &, const NetworkId &, const NetworkId &target, const Unicode::String &params)
    {
        if (!adminEnabled())
            return;
        NetworkId editTarget(target);
        if (editTarget == NetworkId::cms_invalid)
        {
            editTarget = NetworkId(Unicode::wideToNarrow(params));
            if (editTarget == NetworkId::cms_invalid)
            {
                printToChat("A valid target was not passed to editBiography.");
                return;
            }
        }
        CreatureObject *const creature = getCreatureOrPilot(editTarget);
        if (creature && creature->getPlayerObject())
        {
            printToChat("Requesting player biography...");
            CuiActionManager::performAction(cs_editBiography, Unicode::narrowToWide(editTarget.getValueString()));
        }
        else
            printToChat("A the target passed to editBiography is invalid.");
    }

    // the look-at target of the player becomes the pilot of the target ship
    void __cdecl targetPilot(const Command &, const NetworkId &, const NetworkId &target, const Unicode::String &)
    {
        if (!adminEnabled())
            return;
        CreatureObject *const player = CommandCppFuncs::services().getPlayerCreature();     // Game::getPlayerCreature
        if (!player)
            return;
        Object *const object = NetworkIdManager::getObjectById(target);
        if (!object)
            return;
        ClientObject *const client = object->asClientObject();                              // Object vtable +0x40
        if (!client)
            return;
        ShipObject *const ship = client->asShipObject();                                    // ClientObject vtable +0x74
        if (!ship)
            return;
        if (const CreatureObject *const pilot = ship->getPilot())
            player->setLookAtTarget(CachedNetworkId(pilot->getNetworkId()));
    }

    namespace
    {
        const Binding s_adminBindingTable[] = {
            { "setScale", 0x0048c390, &setScale },
            { "setYaw", 0x0048c530, &setYaw },
            { "hideMe", 0x0048c6f0, &hideMe },
            { "reloadAdminTable", 0x0048c930, &reloadAdminTable },
            { "skills", 0x0048ca10, &skills },
            { "spawn", 0x0048cb40, &spawn },
            { "destroy", 0x0048cc50, &destroy },
            { "editBank", 0x0048cd80, &editBank },
            { "editInventory", 0x0048ce90, &editInventory },
            { "editDatapad", 0x0048cfa0, &editDatapad },
            { "examineObjVars", 0x0048d0b0, &examineObjVars },
            { "renamePlayer", 0x0048d230, &renamePlayer },
            { "shownetworkids", 0x0048d400, &shownetworkids },
            { "debugexamine", 0x0048d430, &debugexamine },
            { "unload", 0x0048d540, &unload },
            { "editBiography", 0x0048d680, &editBiography },
            { "targetPilot", 0x0048db90, &targetPilot },
        };
    }

    const Binding *adminBindings() { return s_adminBindingTable; }
    int adminBindingCount() { return static_cast<int>(sizeof(s_adminBindingTable) / sizeof(s_adminBindingTable[0])); }
}
