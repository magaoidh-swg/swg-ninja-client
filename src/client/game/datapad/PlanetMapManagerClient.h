// PlanetMapManagerClient.h -- the client's cache of the planetary map locations the server sends (GetMapLocationsResponseMessage), the player's waypoints
// shown on the map, and the "request locations" round trip.
//
#ifndef SWG_CLIENT_GAME_DATAPAD_PLANETMAPMANAGERCLIENT_H
#define SWG_CLIENT_GAME_DATAPAD_PLANETMAPMANAGERCLIENT_H

#include "NetworkId.h"
#include "Transceiver.h"
#include "Unicode.h"
#include "Vector2d.h"
#include "Watcher.h"

#include <cstdint>
#include <string>
#include <vector>

class ClientWaypointObject;
class GetMapLocationsResponseMessage;

class PlanetMapManagerClient
{
public:
    // the 0x20 byte record the manager stores per location
    struct MapLocation
    {
        NetworkId m_locationId;
        Unicode::String m_locationName;
        Vector2d m_location;        // x, planet z
        uint8_t m_category;
        uint8_t m_subCategory;
        uint8_t m_flags;
        MapLocation() : m_locationId(), m_locationName(), m_location(), m_category(0), m_subCategory(0), m_flags(0) {}
    };

    struct Messages
    {
        struct LocationsReceived
        {
            typedef bool Payload;
        };
        struct LocationsRequested
        {
            typedef bool Payload;
        };
    };

    typedef std::vector<MapLocation> MapLocationVector;
    typedef std::vector<uint8_t> CategoryVector;
    typedef std::vector<Watcher<ClientWaypointObject> > WaypointVector;
    typedef std::vector<ConstWatcher<ClientWaypointObject> > ConstWaypointVector;

    static void install();
    static void remove();
    static void clear();

    static const Unicode::String getLocalizedEncoded(const Unicode::String &category);
    static void receiveLocations(const std::string &planet, const MapLocationVector &locsStatic, const MapLocationVector &locsDynamic,
                                 const MapLocationVector &locsPersist, int versionStatic, int versionDynamic, int versionPersist);

    static void getMapLocations(uint8_t category, MapLocationVector &mlv);
    static const MapLocationVector &getMapLocations(uint8_t category);
    static void getCategories(CategoryVector &sv);
    static void requestEntries();

    static void getPlayerWaypoints(WaypointVector &wv, const Vector2d &pos, const Unicode::String &name);
    static void getPlayerWaypoints(WaypointVector &wv);
    static void getPoiWaypoints(ConstWaypointVector &wv);
    static ClientWaypointObject *findWaypoint(const Vector2d &pos, const Unicode::String &name);

    static Unicode::String localizeHeadingRange(const Vector2d &pos, const Vector2d &target);
    static bool isRequestInProgress();
    static bool isPlanetaryMapEnabled(const std::string &planet);
    static const Unicode::String &findCategoryString(uint8_t category);

    // the server message arrives as a GameNetworkMessage (this build's dispatcher is not a MessageDispatch::Emitter): the Listener body for it
    static void handleGetMapLocationsResponse(const GetMapLocationsResponseMessage &message);   // first branch

    // the two transceivers (payload bool)
    typedef MessageDispatch::Transceiver<const Messages::LocationsReceived::Payload &, Messages::LocationsReceived> LocationsReceivedTransceiver;
    typedef MessageDispatch::Transceiver<const Messages::LocationsRequested::Payload &, Messages::LocationsRequested> LocationsRequestedTransceiver;
    static LocationsReceivedTransceiver &getLocationsReceivedTransceiver();
    static LocationsRequestedTransceiver &getLocationsRequestedTransceiver();

    // test access
    static int getVersionStatic();
    static int getVersionDynamic();
    static int getVersionPersist();
    static const MapLocationVector &getStoredStatic();
    static const MapLocationVector &getStoredDynamic();
    static const MapLocationVector &getStoredPersist();
    static bool isInstalled();
};

#endif
