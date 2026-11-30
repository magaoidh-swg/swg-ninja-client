// PlanetMapManagerClient.cpp -- see PlanetMapManagerClient.h.
#include "PlanetMapManagerClient.h"

#include "CachedNetworkId.h"
#include "ClientObjectExternals.h"
#include "ClientWaypointObject.h"
#include "Container.h"
#include "CreatureObject.h"
#include "DataTable.h"
#include "DataTableManager.h"
#include "DatapadExternals.h"
#include "MapLocationMessages.h"
#include "Message.h"
#include "Object.h"
#include "PlanetMapManager.h"
#include "Receiver.h"
#include "StringId.h"
#include "UnicodeUtils.h"
#include "UtilityDiag.h"
#include "X87Precision.h"

#include <cmath>
#include <cstdio>
#include <map>
#include <set>

namespace
{
    const char *const cs_responseMessage = "GetMapLocationsResponseMessage";
    const char *const cs_sceneChangedMessage = "Game::SCENE_CHANGED";
    const char *const cs_disabledTable = "datatables/planetary_map/disabled_planetary_map.iff";
    const uint32_t cs_waypointTag = 0x53574159;   // 'SWAY'  SharedWaypointObjectTemplate_tag
    const uint32_t cs_missionTag = 0x534d534f;    // 'SMSO'  SharedMissionObjectTemplate_tag

    typedef PlanetMapManagerClient::MapLocation MapLocation;
    typedef PlanetMapManagerClient::MapLocationVector MapLocationVector;

    class Listener : public MessageDispatch::Receiver
    {
    public:
        Listener() : MessageDispatch::Receiver()
        {
            connectToMessage(cs_responseMessage);
            connectToMessage(cs_sceneChangedMessage);
        }

        virtual void receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
        {
            if (message.isType(cs_responseMessage))
            {
                // The original takes the byte stream out of the message itself; in this build the received GameNetworkMessage travels as a
                // MessageDispatch::Message<Archive::ByteStream> (GameMessageEnvelope) holding the packed form (count, type, members)
                const MessageDispatch::Message<Archive::ByteStream> *const envelope = dynamic_cast<const MessageDispatch::Message<Archive::ByteStream> *>(&message);
                if (envelope)
                {
                    Archive::ReadIterator source = envelope->getValue().begin();
                    const GetMapLocationsResponseMessage response(source);           // unpack
                    PlanetMapManagerClient::handleGetMapLocationsResponse(response);
                }
            }
            else if (message.isType(cs_sceneChangedMessage))
            {
                PlanetMapManagerClient::clear();
            }
        }
    };

    Listener *s_listener = 0;
    bool s_requestInProgress = false;
    int s_versionStatic = 0;                                        // version 0 is reserved by the server to force an update
    int s_versionDynamic = 0;
    int s_versionPersist = 0;
    MapLocationVector s_locsStatic;
    MapLocationVector s_locsDynamic;
    MapLocationVector s_locsPersist;
    std::map<uint8_t, MapLocationVector> s_locationTypeEntries;
    const MapLocationVector s_emptyMapLocations;
    std::set<std::string> s_disabledPlanetaryMap;
    std::map<uint8_t, Unicode::String> s_typeStringMap;
    const Unicode::String s_emptyString;

    PlanetMapManagerClient::LocationsReceivedTransceiver s_locationsReceived;
    PlanetMapManagerClient::LocationsRequestedTransceiver s_locationsRequested;

    const Container *containerOf(const Object &object)
    {
        // ContainerInterface::getContainer return the container property cached in the object
        return dynamic_cast<const Container *>(object.getContainerProperty());
    }

    MapLocation makeLocation(const ClientWaypointObject &waypoint, uint8_t category)
    {
        MapLocation ml;
        ml.m_locationId = waypoint.getNetworkId();
        ml.m_location = Vector2d(waypoint.getLocation().x, waypoint.getLocation().z);
        ml.m_locationName = waypoint.getLocalizedName();
        ml.m_category = category;
        return ml;
    }

    MapLocation convert(const NetMapLocation &n)
    {
        MapLocation ml;
        ml.m_locationId = NetworkId(n.locationId);
        ml.m_locationName = Unicode::String(n.locationName.begin(), n.locationName.end());
        ml.m_location = Vector2d(n.x, n.y);
        ml.m_category = n.category;
        ml.m_subCategory = n.subCategory;
        ml.m_flags = n.flags;
        return ml;
    }

    MapLocationVector convert(const std::vector<NetMapLocation> &in)
    {
        MapLocationVector out;
        out.reserve(in.size());
        for (size_t i = 0; i < in.size(); ++i)
            out.push_back(convert(in[i]));
        return out;
    }
}

// ---------------------------------------------------------------------------------------------------------------------

void PlanetMapManagerClient::install()
{
    s_listener = new Listener;
    clear();

    // build the list of planets where the planetary map is disabled
    const std::string disabledPlanetaryMapIff(cs_disabledTable);
    DataTable *const table = DataTableManager::getTable(disabledPlanetaryMapIff, true);
    if (!table)
    {
        UtilityDiag::warning("PlanetMapManagerClient::install() - unable to load data table (%s)", disabledPlanetaryMapIff.c_str());
        return;
    }

    const std::string planetColumn("Planet");
    for (int row = 0; row < table->getNumRows(); ++row)
        s_disabledPlanetaryMap.insert(table->getStringValue(planetColumn, row));

    DataTableManager::close(disabledPlanetaryMapIff);
}

void PlanetMapManagerClient::remove()
{
    delete s_listener;   // the original does not null the pointer
}

bool PlanetMapManagerClient::isInstalled()
{
    return s_listener != 0;
}

void PlanetMapManagerClient::clear()
{
    // once the data is cleared the request can be sent again
    s_requestInProgress = false;
    s_locationTypeEntries.clear();
    s_versionStatic = s_versionDynamic = s_versionPersist = 0;
    s_locsStatic.clear();
    s_locsDynamic.clear();
    s_locsPersist.clear();
}

const Unicode::String PlanetMapManagerClient::getLocalizedEncoded(const Unicode::String &category)
{
    if (category.empty())
        return Unicode::String();

    if (category[0] == '@')
        return StringId(Unicode::wideToNarrow(Unicode::String(category.begin() + 1, category.end()))).localize();

    return category;
}

void PlanetMapManagerClient::getCategories(CategoryVector &sv)
{
    if (ClientObjectExternals::hooks().getSinglePlayer())
    {
        // testing categories 0..11 exist as (empty) entries in single player mode
        for (int i = 0; i < 12; ++i)
            s_locationTypeEntries[static_cast<uint8_t>(i)];
    }

    sv.reserve(sv.size() + s_locationTypeEntries.size());
    for (std::map<uint8_t, MapLocationVector>::const_iterator it = s_locationTypeEntries.begin(); it != s_locationTypeEntries.end(); ++it)
        sv.push_back(it->first);
}

void PlanetMapManagerClient::getMapLocations(uint8_t category, MapLocationVector &mlv)
{
    MapLocationVector &tmp = s_locationTypeEntries[category];

    if (category == PlanetMapManager::getWaypointCategory())
    {
        tmp.clear();
        WaypointVector wv;
        getPlayerWaypoints(wv);
        for (WaypointVector::const_iterator it = wv.begin(); it != wv.end(); ++it)
        {
            const ClientWaypointObject *const waypoint = it->getPointer();
            if (waypoint->getColor() == "invisible")
                continue;
            tmp.push_back(makeLocation(*waypoint, PlanetMapManager::getWaypointCategory()));
        }
    }

    if (category == PlanetMapManager::getPoiCategory())
    {
        tmp.clear();
        ConstWaypointVector wv;
        getPoiWaypoints(wv);
        for (ConstWaypointVector::const_iterator it = wv.begin(); it != wv.end(); ++it)
        {
            const ClientWaypointObject *const waypoint = it->getPointer();
            tmp.push_back(makeLocation(*waypoint, PlanetMapManager::getPoiCategory()));
        }
    }

    mlv = tmp;
}

const PlanetMapManagerClient::MapLocationVector &PlanetMapManagerClient::getMapLocations(uint8_t category)
{
    const std::map<uint8_t, MapLocationVector>::const_iterator it = s_locationTypeEntries.find(category);
    if (it != s_locationTypeEntries.end())
        return it->second;
    return s_emptyMapLocations;
}

void PlanetMapManagerClient::requestEntries()
{
    if (s_requestInProgress)
        return;

    s_requestInProgress = true;
    if (ClientObjectExternals::hooks().getSinglePlayer())
    {
        DatapadExternals::hooks().scheduleSinglePlayerMapPopulation();
    }
    else
    {
        const GetMapLocationsMessage msg(DatapadExternals::hooks().getSceneId(), s_versionStatic, s_versionDynamic, s_versionPersist);
        DatapadExternals::hooks().sendGameMessage(msg, true);
    }

    s_locationsRequested.emitMessage(true);
}

void PlanetMapManagerClient::getPlayerWaypoints(WaypointVector &wv, const Vector2d &pos, const Unicode::String &name)
{
    // Game::getPlayerCreature -> CreatureObject::getDatapad ("datapad" slot); NULL when there is no player / no datapad
    ClientObject *const datapad = DatapadExternals::hooks().getPlayerDatapad();
    if (!datapad)
        return;

    const Container *const container = containerOf(*datapad);
    if (!container)
        return;

    const std::string &sceneId = DatapadExternals::hooks().getSceneId();

    for (ContainerConstIterator containerIterator = container->begin(); containerIterator != container->end(); ++containerIterator)
    {
        const CachedNetworkId &id = *containerIterator;
        Object *const obj = id.getObject();
        if (!obj)
            continue;

        if (obj->getObjectType() == cs_waypointTag)
        {
            ClientWaypointObject *const waypoint = static_cast<ClientWaypointObject *>(obj);
            if (waypoint->isWaypointVisible())
            {
                if (sceneId != waypoint->getPlanetName())
                    continue;

                if (!name.empty())
                {
                    if (name != waypoint->getLocalizedName())
                        continue;

                    const Vector &waypointLoc = waypoint->getLocation();
                    if (static_cast<int>(pos.x) != static_cast<int>(waypointLoc.x) || static_cast<int>(pos.y) != static_cast<int>(waypointLoc.z))
                        continue;

                    wv.push_back(Watcher<ClientWaypointObject>(waypoint));
                    return;
                }

                wv.push_back(Watcher<ClientWaypointObject>(waypoint));
            }
        }
        else if (obj->getObjectType() == cs_missionTag)
        {
            const Container *const missionContainer = containerOf(*obj);
            if (missionContainer)
            {
                for (ContainerConstIterator i = missionContainer->begin(); i != missionContainer->end(); ++i)
                {
                    Object *const child = (*i).getObject();
                    if (child && child->getObjectType() == cs_waypointTag)
                    {
                        ClientWaypointObject *const waypoint = static_cast<ClientWaypointObject *>(child);
                        if (waypoint->isWaypointVisible())
                        {
                            if (sceneId != waypoint->getPlanetName())
                                continue;
                            wv.push_back(Watcher<ClientWaypointObject>(waypoint));
                        }
                    }
                }
            }
        }
    }
}

void PlanetMapManagerClient::getPlayerWaypoints(WaypointVector &wv)
{
    getPlayerWaypoints(wv, Vector2d(0.0f, 0.0f), s_emptyString);
}

void PlanetMapManagerClient::getPoiWaypoints(ConstWaypointVector &wv)
{
    std::vector<const ClientWaypointObject *> poi;
    DatapadExternals::hooks().getPoiWaypoints(poi);

    const std::string &sceneId = DatapadExternals::hooks().getSceneId();
    for (size_t i = 0; i < poi.size(); ++i)
    {
        const ClientWaypointObject *const waypoint = poi[i];
        if (waypoint && waypoint->getPlanetName() == sceneId)
            wv.push_back(ConstWatcher<ClientWaypointObject>(waypoint));
    }
}

ClientWaypointObject *PlanetMapManagerClient::findWaypoint(const Vector2d &pos, const Unicode::String &name)
{
    WaypointVector wv;
    getPlayerWaypoints(wv, pos, name);
    if (wv.empty())
        return 0;
    return wv.back().getPointer();
}

void PlanetMapManagerClient::receiveLocations(const std::string &planet, const MapLocationVector &locsStatic, const MapLocationVector &locsDynamic,
                                              const MapLocationVector &locsPersist, int versionStatic, int versionDynamic, int versionPersist)
{
    if (!s_requestInProgress)
        UtilityDiag::warning("PlanetMapManagerClient received locations but no request was in progress");

    s_requestInProgress = false;

    const std::string &sceneId = DatapadExternals::hooks().getSceneId();
    if (planet != sceneId)
    {
        UtilityDiag::warning("PlanetMapManagerClient received planet locations for %s, but we are now on %s", planet.c_str(), sceneId.c_str());
        return;
    }

    // a version of 0 forces the update, otherwise a list is only replaced when its version changed
    if (versionStatic == 0 || versionStatic != s_versionStatic)
    {
        s_versionStatic = versionStatic;
        if (&locsStatic != &s_locsStatic)
            s_locsStatic = locsStatic;
    }
    if (versionDynamic == 0 || versionDynamic != s_versionDynamic)
    {
        s_versionDynamic = versionDynamic;
        if (&locsDynamic != &s_locsDynamic)
            s_locsDynamic = locsDynamic;
    }
    if (versionPersist == 0 || versionPersist != s_versionPersist)
    {
        s_versionPersist = versionPersist;
        if (&locsPersist != &s_locsPersist)
            s_locsPersist = locsPersist;
    }

    s_locationTypeEntries.clear();

    for (MapLocationVector::const_iterator it = s_locsStatic.begin(); it != s_locsStatic.end(); ++it)
        s_locationTypeEntries[it->m_category].push_back(*it);
    for (MapLocationVector::const_iterator it = s_locsDynamic.begin(); it != s_locsDynamic.end(); ++it)
        s_locationTypeEntries[it->m_category].push_back(*it);
    for (MapLocationVector::const_iterator it = s_locsPersist.begin(); it != s_locsPersist.end(); ++it)
        s_locationTypeEntries[it->m_category].push_back(*it);

    // add the special poi waypoints
    ConstWaypointVector wv;
    getPoiWaypoints(wv);
    for (ConstWaypointVector::const_iterator it = wv.begin(); it != wv.end(); ++it)
    {
        const MapLocation ml = makeLocation(*it->getPointer(), PlanetMapManager::getPoiCategory());
        s_locationTypeEntries[ml.m_category].push_back(ml);
    }

    s_locationsReceived.emitMessage(true);
}

// the GetMapLocationsResponseMessage branch
void PlanetMapManagerClient::handleGetMapLocationsResponse(const GetMapLocationsResponseMessage &msg)
{
    receiveLocations(msg.getPlanetName(), convert(msg.getMapLocationsStatic()), convert(msg.getMapLocationsDynamic()), convert(msg.getMapLocationsPersist()),
                     msg.getVersionStatic(), msg.getVersionDynamic(), msg.getVersionPersist());
}

// The retail client runs the x87 with 24 bit precision control: every add / subtract / multiply / square root of the original code is rounded
// to a float (X87::Rounder), fpatan and the final store are the float conversion of the angle.
Unicode::String PlanetMapManagerClient::localizeHeadingRange(const Vector2d &pos, const Vector2d &target)
{
    static const X87::Rounder r;
    const double dx = r(static_cast<double>(target.x) - static_cast<double>(pos.x));
    const double dy = r(static_cast<double>(target.y) - static_cast<double>(pos.y));
    const double dx2 = r(dx * dx);
    const double dy2 = r(dy * dy);
    const int mag = static_cast<int>(r(std::sqrt(r(dx2 + dy2))));    // truncated toward zero
    const float theta = static_cast<float>(std::atan2(dx, dy));      // fpatan(dx, dy) stored as a float

    static const char *const abbrevs[] = {"S", "SW", "W", "NW", "N", "NE", "E", "SE"};
    static const float f_num_abbrevs = 8.0f;
    static const float angle_increment = static_cast<float>(r(r(2.0 / static_cast<double>(f_num_abbrevs)) * 3.1415927410125732));
    //-- transformed so zero radians is north
    const float start_angle = static_cast<float>(r(angle_increment * 0.5) - 3.1415927410125732);

    int index = 0;
    for (int i = 0; i < 8; ++i)
    {
        const double target_angle = r(r(static_cast<double>(i) * static_cast<double>(angle_increment)) + static_cast<double>(start_angle));
        if (!(target_angle <= static_cast<double>(theta)))
        {
            index = i;
            break;
        }
    }

    char buf[128];
    _snprintf_s(buf, sizeof(buf), _TRUNCATE, "%5dm %3s", mag, abbrevs[index]);
    return Unicode::narrowToWide(buf);
}

bool PlanetMapManagerClient::isRequestInProgress()
{
    return s_requestInProgress;
}

bool PlanetMapManagerClient::isPlanetaryMapEnabled(const std::string &planet)
{
    return s_disabledPlanetaryMap.find(planet) == s_disabledPlanetaryMap.end();
}

const Unicode::String &PlanetMapManagerClient::findCategoryString(uint8_t category)
{
    const std::map<uint8_t, Unicode::String>::const_iterator it = s_typeStringMap.find(category);
    if (it != s_typeStringMap.end())
        return it->second;

    const Unicode::String localized = PlanetMapManager::findCategoryStringId(category).localize();
    s_typeStringMap.insert(std::make_pair(category, localized));
    const std::map<uint8_t, Unicode::String>::const_iterator found = s_typeStringMap.find(category);
    if (found != s_typeStringMap.end())
        return found->second;
    return s_emptyString;
}

PlanetMapManagerClient::LocationsReceivedTransceiver &PlanetMapManagerClient::getLocationsReceivedTransceiver()
{
    return s_locationsReceived;
}

PlanetMapManagerClient::LocationsRequestedTransceiver &PlanetMapManagerClient::getLocationsRequestedTransceiver()
{
    return s_locationsRequested;
}

int PlanetMapManagerClient::getVersionStatic() { return s_versionStatic; }
int PlanetMapManagerClient::getVersionDynamic() { return s_versionDynamic; }
int PlanetMapManagerClient::getVersionPersist() { return s_versionPersist; }
const PlanetMapManagerClient::MapLocationVector &PlanetMapManagerClient::getStoredStatic() { return s_locsStatic; }
const PlanetMapManagerClient::MapLocationVector &PlanetMapManagerClient::getStoredDynamic() { return s_locsDynamic; }
const PlanetMapManagerClient::MapLocationVector &PlanetMapManagerClient::getStoredPersist() { return s_locsPersist; }
