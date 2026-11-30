// DroidCommandScreenHost.cpp -- the production SwgCuiDroidCommandHost: the programming of a droid goes to the server as controller message 0x435.
#include "SwgCuiDroidCommandHost.h"

#include "ControllerPayloads.h"
#include "CreatureObject.h"
#include "Game.h"
#include "GameNetwork.h"
#include "ObjControllerMessages.h"
#include "ScreenHostsInternal.h"

#include <memory>

namespace
{
    class ProductionDroidCommandHost : public SwgCuiDroidCommandHost
    {
    public:
        bool sendProgramming(const Programming &programming) override                               // Controller::appendMessage(0x435, 0, message, 0x23)
        {
            const CreatureObject *const player = Game::getPlayerCreature();                                    // the original tests the creature and its controller at +0x2C
            if (!player || !player->getController() || !GameNetwork::isInstalled())
                return false;
            DroidCommandProgrammingData *const payload = new DroidCommandProgrammingData;
            payload->commands = programming.commands;
            for (size_t i = 0; i < programming.chipsToAdd.size(); ++i)
                payload->chipsA.push_back(programming.chipsToAdd[i].getValue());
            for (size_t i = 0; i < programming.chipsToRemove.size(); ++i)
                payload->chipsB.push_back(programming.chipsToRemove[i].getValue());
            payload->droid = programming.droid.getValue();
            const ObjControllerMessage wire(0x23, player->getNetworkId().getValue(), std::shared_ptr<ControllerMessageData>(payload));
            GameNetwork::send(wire, true);
            return true;
        }
    };

    ProductionDroidCommandHost s_droidCommandHost;
}

void ScreenHostsInternal::installDroidCommandHost() { SwgCuiDroidCommandHost::setHost(&s_droidCommandHost); }
void ScreenHostsInternal::removeDroidCommandHost() { SwgCuiDroidCommandHost::setHost(nullptr); }
bool ScreenHostsInternal::isDroidCommandHostInstalled() { return &SwgCuiDroidCommandHost::get() == &s_droidCommandHost; }
