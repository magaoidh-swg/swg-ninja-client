// WaypointScreenHost.cpp -- the live bindings of the waypoint code: ClientWaypointObject's hooks (current planet, group waypoint
// preference, terrain height, the Transceivers of the datapad screens), the PlayerObject waypoint / quest messages, the poi manager's host, the mission waypoints of
// ObjectSocialExternals and the planet map's poi list (DatapadExternals).
#include "ScreenHostsInternal.h"

#include "Callback.h"
#include "CellProperty.h"
#include "ClientMissionObject.h"
#include "ClientWaypointObject.h"
#include "ConfigClientUserInterface.h"
#include "ContainerInterface.h"
#include "Controller.h"
#include "ControllerPayloads.h"
#include "ControllerWirePayload.h"
#include "CuiPoiManager.h"
#include "CuiPreferences.h"
#include "CuiSkillManager.h"
#include "DatapadExternals.h"
#include "Game.h"
#include "NetworkIdManager.h"
#include "ObjectSocialExternals.h"
#include "PlayerObject.h"
#include "SwgCuiDatapadMessages.h"
#include "TerrainObject.h"
#include "VolumeContainer.h"
#include "Waypoint.h"

namespace
{
    bool s_installed = false;

    // CuiPreferences::getShowGroupWaypointsCallback -> the receiver (vtable .. performCallback)
    class ShowGroupWaypointsReceiver : public CallbackReceiver
    {
    public:
        explicit ShowGroupWaypointsReceiver(void (*changed)()) : m_changed(changed) {}
        virtual void performCallback() { m_changed(); }

    private:
        void (*m_changed)();
    };
    ShowGroupWaypointsReceiver *s_receiver = nullptr;

    void connectShowGroupWaypoints(void (*changed)())
    {
        if (s_receiver)
            return;
        s_receiver = new ShowGroupWaypointsReceiver(changed);
        CuiPreferences::getShowGroupWaypointsCallback().attachReceiver(*s_receiver);
    }

    // multiplayer branch: the player creature's controller (+0x2c) appends 0x11c with a MessageQueueNetworkId of the object, flags 0x83
    // (send, reliable, to the server).  The payload of 0x11c is a NetworkId on the wire (ControllerPayloadFactory).
    void requestWaypointAtObject(Object &player, const NetworkId &object)
    {
        Controller *const controller = player.getController();
        if (!controller)
            return;
        std::shared_ptr<NetworkIdData> data(new NetworkIdData(0x11c));
        data->networkId = object.getValue();
        controller->appendMessage(0x11c, 0.0f, new MessageQueueWirePayload(0x11c, data), 0x83);
    }

    bool terrainHeight(const Vector &position, float &height)
    {
        TerrainObject *const terrain = TerrainObject::getInstance();
        if (!terrain)
            return false;
        float found = height;
        if (!terrain->getHeight(position, found))
            return false;
        height = found;
        return true;
    }

    // CuiPoiManager's host: the poi waypoints are waypoint objects that are not active until the player switches them on
    class PoiHost : public CuiPoiManager::Host
    {
    public:
        ClientWaypointObject *createClientWaypoint(const Unicode::String &name, const std::string &planet, const Vector &location, const std::string &color, bool active,
                                                   const char *appearance, bool isPoi) override
        {
            return ClientWaypointObject::createClientWaypoint(name, planet, location, color, active, appearance, isPoi, false);
        }
        void setDescription(ClientWaypointObject &waypoint, const StringId &description) override { waypoint.setDescription(description); }
        bool getFatalOnBadPoiEntry() override { return ConfigClientUserInterface::getFatalOnBadPoiEntry(); }
        void destroyWaypoint(ClientWaypointObject *waypoint) override { delete waypoint; }                                                       // (**vtable)(1)
    };
    PoiHost s_poiHost;
}

void ScreenHostsInternal::installWaypointHost()
{
    if (s_installed)
        return;
    s_installed = true;

    ClientWaypointObject::Hooks &w = ClientWaypointObject::hooks();
    w.getNonInstanceSceneId = &Game::getNonInstanceSceneId;
    w.getShowGroupWaypoints = &CuiPreferences::getShowGroupWaypoints;
    w.isSpace = &Game::isSpace;
    w.getTerrainHeight = &terrainHeight;
    w.connectShowGroupWaypoints = &connectShowGroupWaypoints;
    w.emitActivatedChanged = &SwgCuiDatapadMessages::emitActivatedChanged;          // ClientWaypointObject::Messages::ActivatedChanged
    w.emitLocationChanged = &SwgCuiDatapadMessages::emitLocationChanged;            // ...::LocationChanged
    w.emitColorChanged = &SwgCuiDatapadMessages::emitColorChanged;                  // ...::ColorChanged
    w.requestWaypointAtObject = &requestWaypointAtObject;                          // controller message 0x11c

    PlayerObject::Hooks &p = PlayerObject::hooks();
    p.localizeSkillTitle = &CuiSkillManager::localizeSkillTitle;                    // the callbacks of the title and the privilege byte
    p.waypointsChanged = &SwgCuiDatapadMessages::emitWaypointsChanged;              // PlayerObject::Messages::WaypointsChanged
    p.completedQuestsChanged = &SwgCuiDatapadMessages::emitCompletedQuestsChanged;
    p.activeQuestsChanged = &SwgCuiDatapadMessages::emitActiveQuestsChanged;
    p.questsChanged = &SwgCuiDatapadMessages::emitQuestsChanged;

    // the planet map's poi waypoints (PlanetMapManagerClient::getPoiWaypoints -> the vector)
    DatapadExternals::hooks().getActiveWaypoints = [](std::vector<const ClientWaypointObject *> &out) { ClientWaypointObject::getPoiWaypoints(out); };

    // the mission waypoints (ClientMissionObject::Callbacks::WaypointChange)
    ObjectSocialExternals::Hooks &s = ObjectSocialExternals::hooks();
    s.createClientWaypoint = [](const Waypoint &waypoint) { return ClientWaypointObject::createClientWaypoint(waypoint, false); };
    s.assignWaypoint = [](ClientWaypointObject &target, const Waypoint &waypoint) { target.assignWaypoint(waypoint); };
    s.findWaypointObject = [](const NetworkId &id) -> ClientWaypointObject * {
        return dynamic_cast<ClientWaypointObject *>(NetworkIdManager::getObjectById(id));
    };
    s.addToMissionContainer = [](ClientMissionObject &mission, ClientWaypointObject &waypoint) -> bool {
        VolumeContainer *const container = ContainerInterface::getVolumeContainer(mission);
        if (!container)
            return false;
        Container::ContainerErrorCode error = Container::CEC_Success;
        return container->add(waypoint, error, false);
    };
    s.destroyWaypointObject = [](ClientWaypointObject *waypoint) { delete waypoint; };

    CuiPoiManager::setHost(&s_poiHost);
}

void ScreenHostsInternal::removeWaypointHost()
{
    if (!s_installed)
        return;
    s_installed = false;
    CuiPoiManager::setHost(nullptr);
    ClientWaypointObject::resetHooks();
}

bool ScreenHostsInternal::isWaypointHostInstalled() { return s_installed; }
