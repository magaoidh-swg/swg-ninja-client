// CraftScreenHosts.cpp -- the production CuiCraftManagerHost (the crafting session manager behind the crafting windows) over Game and the player's PlayerObject, so that the
// crafting screens work without a CuiManagersHost.  The members the library default already answers from reconstructed classes (the hopper slot lookups, the message boxes)
// are inherited (TangibleObject::startCrafting / stopCrafting run there since); the single player simulator is not reconstructed and keeps logging.
#include "CuiCraftManagerHost.h"

#include "CachedNetworkId.h"
#include "ClientObject.h"
#include "Controller.h"
#include "CreatureObject.h"
#include "CuiPreferences.h"
#include "Game.h"
#include "PlayerObject.h"
#include "ScreenHostsInternal.h"

namespace
{
    class ProductionCraftManagerHost : public CuiCraftManagerHost
    {
    public:
        bool isSinglePlayer() override { return Game::getSinglePlayer(); }
        bool hasController() override
        {
            const Object *const player = Game::getPlayer();
            return player && player->getController() != nullptr;                                                    // Object +0x2c
        }
        void appendControllerMessage(int message, MessageQueue::Data *data) override                                // controller, message, 0, data, 0x83
        {
            Object *const player = Game::getPlayer();
            Controller *const controller = player ? player->getController() : nullptr;
            if (!controller)
            {
                delete data;
                CuiCraftManagerHost::unimplemented("CuiCraftManagerHost::appendControllerMessage: no player controller (Game::getPlayer)");
                return;
            }
            controller->appendMessage(message, 0.0f, data, 0x83);                                                    // SEND | RELIABLE | DEST_SERVER
        }
        int getPlayerCraftingStage() override { const PlayerObject *const p = Game::getPlayerObject(); return p ? p->getCraftingStage() : 0; }
        int getPlayerCraftingLevel() override { const PlayerObject *const p = Game::getPlayerObject(); return p ? p->getExperimentFlag() : 0; }
        int getPlayerExperimentPoints() override { const PlayerObject *const p = Game::getPlayerObject(); return p ? p->getExperimentationPoints() : 0; }
        ClientObject *getCraftingStation() override
        {
            const PlayerObject *const p = Game::getPlayerObject();
            if (!p)
                return nullptr;
            const CachedNetworkId station(p->getNearestCraftingStation());
            Object *const o = station.getObject();
            return o ? o->asClientObject() : nullptr;
        }
        bool getConfirmCrafting() override { return CuiPreferences::getConfirmCrafting(); }
        // The failed station request answers with the examine of what the player looks at: the look-at target of the player creature (+0x598,
        // the value of the variable at +0x588) goes to Cui::MenuInfoTypes::executeCommandForMenu(EXAMINE = 7, id, 0): the data driven command of the type
        // ("examine") enqueued at the target.  It uses the shared ScreenHostsInternal::executeCommandForMenu with its guards.
        void examineLookAtTarget() override
        {
            const CreatureObject *const creature = Game::getPlayerCreature();
            if (!creature)
                return;
            const NetworkId lookAt = creature->getLookAtTarget().getNetworkId();                                     // copy of +0x598
            if (!lookAt.isValid())                                                                                    // no look-at target, no command
                return;
            ScreenHostsInternal::executeCommandForMenu(7, lookAt, 0);
        }
    };

    ProductionCraftManagerHost s_craftManagerHost;
}

void ScreenHostsInternal::installCraftManagerHost() { CuiCraftManagerHost::setHost(&s_craftManagerHost); }
void ScreenHostsInternal::removeCraftManagerHost() { CuiCraftManagerHost::setHost(nullptr); }
bool ScreenHostsInternal::isCraftManagerHostInstalled() { return &CuiCraftManagerHost::get() == &s_craftManagerHost; }
