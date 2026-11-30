// ClientWaypointObject.h -- the in-world and datapad representation of a waypoint.
//
// The class statics:
//   lists (std::vector of watchers)  regular (shared_waypoint.iff objects), poi (ConstWatchers),
//                                    active (the waypoints whose active flag is set), the active list saved by the single waypoint mode
//   tables install: datatables/player/waypoint_planets.iff (planet -> "appearance/" + column 1, row "default" = the fallback, map) and
//            datatables/player/waypoint_map.iff (colour name -> world waypoint template + VectorArgb a, r, g, b of columns 2 .. 5, map); lazily run by
//            the getters, then the CuiPreferences "show group waypoints" receiver is connected
//   functions: planet appearance, createWorldWaypoint (colour -> object template -> object), random colour name, planet name without the
//   instance mark "_2", the single waypoint mode (one non group waypoint active at a time), getPlanetName,
//   assign from a Waypoint, createClientWaypoint(Waypoint, isGroup), createClientWaypoint(name, planet, location, colour, active, appearance,
//   isPoi, isGroup), createWaypointForObject, setWaypointActive, the waypoint requests,
//   the active / location / planet / colour callbacks, removeWorldObject, createWorldObject,
//   alter, colour as VectorArgb, setDescription, the one second tick that switches off the waypoints of other planets.
// The Transceiver emits of the callbacks (ActivatedChanged, LocationChanged, ColorChanged) go through ClientWaypointObject::hooks: their listeners are screens
// above this library (bound by the application to SwgCuiDatapadMessages).
// UNIMPLEMENTED: the original sends the controller message 0x11c (MessageQueueNetworkId) in a non single player game; the message class is not implemented.
#ifndef SWG_CLIENT_GAME_OBJECT_CLIENTWAYPOINTOBJECT_H
#define SWG_CLIENT_GAME_OBJECT_CLIENTWAYPOINTOBJECT_H

#include "Colors.h"
#include "IntangibleObject.h"
#include "StringId.h"
#include "Vector.h"

#include <string>
#include <vector>

class Waypoint;
class WaypointDataBase;

class ClientWaypointObject : public IntangibleObject
{
public:
    // The calls the waypoint code makes into the rest of the client (Game, CuiPreferences, the terrain, the Transceivers of the screens).  Every pointer may be null; the
    // defaults are the neutral answers (no terrain, empty scene id, group waypoints off, no listeners).
    struct Hooks
    {
        const std::string &(*getNonInstanceSceneId)();                              // the scene id without the instance mark
        bool (*getShowGroupWaypoints)();                                            // CuiPreferences::getShowGroupWaypoints
        bool (*isSpace)();                                                          // Game::isSpace
        bool (*getTerrainHeight)(const Vector &position, float &height);           // TerrainObject::getInstance + getHeight: false without terrain or when the height cannot be found
        // CuiPreferences::getShowGroupWaypointsCallback.attachReceiver: `changed` is the body of the receiver
        void (*connectShowGroupWaypoints)(void (*changed)());
        void (*emitActivatedChanged)(const ClientWaypointObject &);                 // ClientWaypointObject::Messages::ActivatedChanged
        void (*emitLocationChanged)(const ClientWaypointObject &);                  // LocationChanged
        void (*emitColorChanged)(const ClientWaypointObject &);                     // ColorChanged
        // multiplayer branch: player->getController->appendMessage(0x11c, 0.0f, new MessageQueueNetworkId(object id), 0x83).
        // `player` is the player creature.  Default: logs UNIMPLEMENTED.
        void (*requestWaypointAtObject)(Object &player, const NetworkId &object);
        Hooks();
    };
    static Hooks &hooks();
    static void resetHooks();

    explicit ClientWaypointObject(const SharedObjectTemplate *newTemplate);
    virtual ~ClientWaypointObject();

    virtual float alter(float time);

    const NetworkId &getCell() const { return m_cell.get(); }                  // +0x2c8
    const Vector &getLocation() const { return m_location.get(); }
    std::string getPlanetName() const;                                         // the planet name without the instance mark
    const std::string &getRawPlanetName() const { return m_planetName.get(); }
    const Unicode::String &getRegionName() const { return m_regionName.get(); }
    const std::string &getColor() const { return m_waypointColor.get(); }
    const std::string &getAppearanceName() const { return m_appearance; }      // +0x398
    bool isWaypointActive() const { return m_waypointActive.get(); }
    bool isWaypointVisible() const { return m_waypointVisible.get(); }
    const StringId &getDescription() const { return m_description; }          // 0x3a4 (SwgCuiInventoryInfo shows it as the description of a waypoint)
    bool isPoi() const { return m_isPoi; }
    bool isGroupWaypoint() const { return m_isGroupWaypoint; }
    ClientWaypointObject *getWorldObject() const { return m_worldObject.getPointer(); }   // +0x394
    VectorArgb getColorArgb() const;                                           // for this waypoint's colour name

    bool setWaypointActive(bool active);                                       // asks the server (setWaypointActiveStatus) and sets the variable
    // does this waypoint object stand for the waypoint data of a mail attachment?  Only an object that is not in a cell, with the same x / z, the same planet
    // (without the instance mark) and, when the data has a name, the same localized name.  CuiPersistentMessageManager::checkDatapadSaveOk walks the datapad with it.
    bool matchesWaypointData(const WaypointDataBase &data) const;
    void setDescription(const StringId &description);
    void assignWaypoint(const Waypoint &waypoint);                             // ClientWaypointObject::operator=(Waypoint)

    // ---- the static tables and lists ------------------------------------------------------------------------------------------------------------------------
    static void install();
    static void remove();                                                      // the exit chain function registered: drops the tables
    static bool isInstalled();
    static const std::string &getPlanetAppearanceName(const std::string &planet);
    static ClientWaypointObject *createWorldWaypoint(const std::string &color);     // the object is not in the world yet
    static const std::string &getRandomColorName();
    static std::string getNonInstancePlanetName(const std::string &planet);
    static VectorArgb getColorArgb(const std::string &colorName);              // VectorArgb::solidWhite, for an unknown name
    static size_t getColorCount();
    static void getRandomColorChoices(std::vector<std::string> &out);          // test support: the keys of the colour map in order

    // pointers of the watchers that are still alive
    static void getActiveWaypoints(std::vector<ClientWaypointObject *> &out);
    // every slot of the active list as hands it out (8 byte watchers: a dead one is a null slot), for the callers that index by slot
    static void getActiveWaypointSlots(std::vector<ClientWaypointObject *> &out);
    static void getRegularWaypoints(std::vector<ClientWaypointObject *> &out);
    static void getPoiWaypoints(std::vector<const ClientWaypointObject *> &out);
    static size_t getRegularWaypointCount();
    static size_t getActiveWaypointCount();
    static size_t getPoiWaypointCount();
    static size_t getSavedWaypointCount();                                     // the single waypoint mode

    // the single waypoint mode: the active waypoints are saved when it is switched on and switched on again when it goes off; with it on, one
    // non group waypoint (selected, else the first candidate) stays active.  `selected` is dynamic_cast to ClientWaypointObject.
    static void setSingleWaypointMode(bool on, Object *selected, bool force);
    static bool isSingleWaypointMode();
    static void update(float elapsedTime);                                     // Game::runGameLoopOnce: once a second, waypoints active on another planet go off

    // ---- creation --------------------------------------------------------------------------------------------------------------------------------------------
    static ClientWaypointObject *createClientWaypoint(const Waypoint &waypoint, bool isGroup);
    static ClientWaypointObject *createClientWaypoint(const Unicode::String &name, const std::string &planet, const Vector &location, const std::string &color,
                                                      bool active, const char *appearance, bool isPoi, bool isGroup = false);
    static ClientWaypointObject *createWaypointForObject(ClientObject &object);
    static void requestWaypointForObject(Object &object);
    static void requestWaypoint(const WaypointDataBase &data);
    static void requestWaypoint(const Unicode::String &name, const Vector &position);  // the current scene
    static void requestWaypoint(const Unicode::String &name, const std::string &planet, const Vector &position);

private:
    ClientWaypointObject(const ClientWaypointObject &);
    ClientWaypointObject &operator=(const ClientWaypointObject &);

    // the change callbacks of the variables (the vtables call them when the value changed)
    struct Callbacks
    {
        struct ActiveChange { void modified(ClientWaypointObject &target, const bool &oldValue, const bool &value, bool isLocal) const; };
        struct LocationChange { void modified(ClientWaypointObject &target, const Vector &oldValue, const Vector &value, bool isLocal) const; };
        struct PlanetChange { void modified(ClientWaypointObject &target, const std::string &oldValue, const std::string &value, bool isLocal) const; };
        struct ColorChange { void modified(ClientWaypointObject &target, const std::string &oldValue, const std::string &value, bool isLocal) const; };
    };

    static void showGroupWaypointsChanged();                                   // the body of the preference receiver
    void createWorldObject();
    void removeWorldObject();

    Archive::AutoDeltaVariableCallback<bool, Callbacks::ActiveChange, ClientWaypointObject> m_waypointActive;           // +0x2a0
    Archive::AutoDeltaVariable<NetworkId> m_cell;                                                                        // +0x2b8
    Archive::AutoDeltaVariableCallback<Vector, Callbacks::LocationChange, ClientWaypointObject> m_location;               // +0x2d8
    Archive::AutoDeltaVariableCallback<std::string, Callbacks::PlanetChange, ClientWaypointObject> m_planetName;          // +0x304
    Archive::AutoDeltaVariable<Unicode::String> m_regionName;                                                            // +0x330
    Archive::AutoDeltaVariable<bool> m_waypointVisible;                                                                  // +0x354
    Archive::AutoDeltaVariableCallback<std::string, Callbacks::ColorChange, ClientWaypointObject> m_waypointColor;         // +0x364
    Watcher<ClientWaypointObject> m_worldObject;                                                                          // +0x390
    std::string m_appearance;                                                                                            // +0x398
    StringId m_description;                                                                                              // +0x3a4
    bool m_isPoi;                                                                                                        // +0x3c0 bit 0
    bool m_isGroupWaypoint;                                                                                              // bit 1
};

#endif
