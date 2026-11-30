// MissionScreenHost.cpp -- the production CuiMissionHost: the mission terminal screens (SwgCuiMissionBrowser, SwgCuiMissionDetails, CuiMissionManager) over Game, the region
// table, the message boxes, the 3D details viewer widget and the object template list.  The members the library default already answers (the player controller message
// path, the player position, the datapad membership of a mission) are inherited unless listed here.
// The mission waypoint search (the container walk with the invisible colour test of SwgCuiMissionDetails::setDetails) and ClientWaypointObject::setWaypointActive
// are bound too (the "Waypoint" button of the details window).
#include "CuiMissionHost.h"

#include "ClientMissionObject.h"
#include "ClientObject.h"
#include "ClientRegionManager.h"
#include "ClientWaypointObject.h"
#include "ContainedByProperty.h"
#include "Container.h"
#include "ContainerInterface.h"
#include "Controller.h"
#include "CreatureObject.h"
#include "CuiMessageBox.h"
#include "Game.h"
#include "GameNetwork.h"
#include "MissionMessages.h"
#include "ObjControllerMessages.h"
#include "ObjectTemplate.h"
#include "ObjectTemplateList.h"
#include "ScreenHostsInternal.h"
#include "UIWidget.h"
#include "Waypoint.h"

#include <memory>

namespace
{
    CuiMessageBox *asBox(CuiMissionHost::BoxHandle handle) { return static_cast<CuiMessageBox *>(handle); }

    class ProductionMissionHost : public CuiMissionHost
    {
    public:
        bool hasPlayerController() override                                                                          // Game::getPlayer() != 0 && its controller (Object +0x2c)
        {
            const Object *const player = Game::getPlayer();
            return player && player->getController() != nullptr;
        }
        bool appendPlayerMessage(int message, MessageQueue::Data *data, uint32_t flags) override                    // Controller::appendMessage -> the ObjController message of the player
        {
            bool queued = false;
            const Object *const player = Game::getPlayer();
            if (player && player->getController() && GameNetwork::isInstalled())
            {
                const std::unique_ptr<ObjControllerMessage> wire = MissionWire::buildRequest(player->getNetworkId().getValue(), message, data);
                if (wire)
                {
                    GameNetwork::send(*wire, (flags & 2u) != 0);
                    queued = true;
                }
                else
                    CuiMissionHost::unimplemented("CuiMissionHost::appendPlayerMessage: the controller message has no wire form");
            }
            delete data;
            return queued;
        }
        bool getPlayerPosition(Vector &out) override                                                                // Game::getPlayer->getTransform_o2w position
        {
            const Object *const player = Game::getPlayer();
            if (!player)
                return false;
            out = player->getTransform_o2w().getPosition_p();
            return true;
        }
        std::string getSceneId() override { return Game::getSceneId(); }
        StringId getRegionAtPoint(const std::string &sceneId, const Vector &coordinates) override
        {
            return ClientRegionManager::getRegionAtPoint(sceneId, coordinates);
        }

        BoxHandle createWaitBox(const Unicode::String &text) override                                                // createMessageBox(text, 0, 1, 0) + setRunner(true, true)
        {
            CuiMessageBox *const box = CuiMessageBox::createMessageBox(text, nullptr, true, false);
            if (box)
                box->setRunner(true, true);
            return box;
        }
        BoxHandle createConfirmBox(const Unicode::String &text) override { return CuiMessageBox::createOkCancelBox(text, nullptr, true); }
        void closeBox(BoxHandle box) override { if (box) asBox(box)->closeMessageBox(); }
        void connectBox(BoxHandle box, MessageDispatch::Receiver &receiver) override { if (box) asBox(box)->connectToMessages(receiver); }
        void createInfoBox(const Unicode::String &text) override { CuiMessageBox::createInfoBox(text, nullptr, true); }
        bool decodeBoxMessage(const MessageDispatch::MessageBase &message, BoxMessage &out) override                 // the dynamic_casts of the listener
        {
            const CuiMessageBox::BoxMessage *const boxMessage = dynamic_cast<const CuiMessageBox::BoxMessage *>(&message);
            if (!boxMessage)
                return false;
            out.box = const_cast<CuiMessageBox *>(boxMessage->getMessageBox());
            if (message.isType(CuiMessageBox::Messages::COMPLETED))
            {
                out.kind = BoxMessage::K_completed;
                if (const CuiMessageBox::CompletedMessage *const completed = dynamic_cast<const CuiMessageBox::CompletedMessage *>(&message))
                    out.buttonType = static_cast<int>(completed->getButtonType());
            }
            else if (message.isType(CuiMessageBox::Messages::CLOSED))
                out.kind = BoxMessage::K_closed;
            else
                out.kind = BoxMessage::K_none;
            return true;
        }

        CuiMissionViewer &getViewer(UIWidget &widget) override                                                      // the CuiWidget3dObjectListViewer behind the "viewer" CodeData widget
        {
            if (CuiMissionViewer *const viewer = dynamic_cast<CuiMissionViewer *>(&widget))
                return *viewer;
            return CuiMissionHost::getViewer(widget);
        }
        Object *createTargetObject(uint32_t appearanceCrc) override                                                  // the template's object, then endBaselines (slot 0x7c)
        {
            const ObjectTemplate *const objectTemplate = ObjectTemplateList::fetch(appearanceCrc);
            if (!objectTemplate)
                return nullptr;
            Object *const object = objectTemplate->createObject();
            objectTemplate->releaseReference();
            if (object)
                if (ClientObject *const client = object->asClientObject())
                    client->endBaselines();
            return object;
        }
        void destroyTargetObject(Object *object) override { delete object; }                                         // the deleting destructor (slot 0)
        bool isMissionInPlayerDatapad(const ClientMissionObject &mission) override
        {
            const CreatureObject *const player = Game::getPlayerCreature();
            const ContainedByProperty *const property = mission.getContainedByProperty();
            if (!player || !property)
                return false;
            return property->getContainedBy() == player->getDatapad();
        }
        bool missionHasContainer(const ClientMissionObject &mission) override { return mission.getContainerProperty() != nullptr; }
        // every content of the mission's container (Container::begin / end) that is a ClientWaypointObject and whose colour is not the invisible
        // one (Waypoint::getColorNameById(0)) -- the LAST such content stays (the loop does not stop at the first)
        ClientWaypointObject *findMissionWaypoint(const ClientMissionObject &mission) override
        {
            const Container *const container = ContainerInterface::getContainer(static_cast<const Object &>(mission));
            if (!container)
                return nullptr;
            ClientWaypointObject *found = nullptr;
            const std::string &invisible = Waypoint::getColorNameById(0);
            for (ContainerConstIterator i = container->begin(); i != container->end(); ++i)
            {
                ClientWaypointObject *const waypoint = dynamic_cast<ClientWaypointObject *>((*i).getObject());
                if (waypoint && waypoint->getColor() != invisible)
                    found = waypoint;
            }
            return found;
        }
        void setWaypointActive(ClientWaypointObject &waypoint, bool active) override { waypoint.setWaypointActive(active); }
    };

    ProductionMissionHost s_missionHost;
}

void ScreenHostsInternal::installMissionHost() { CuiMissionHost::setHost(&s_missionHost); }
void ScreenHostsInternal::removeMissionHost() { CuiMissionHost::setHost(nullptr); }
bool ScreenHostsInternal::isMissionHostInstalled() { return &CuiMissionHost::get() == &s_missionHost; }
