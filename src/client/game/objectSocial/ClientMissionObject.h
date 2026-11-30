// ClientMissionObject.h -- the client representation of a mission (an IntangibleObject that lives in the mission bag / the mission terminal): description,
// difficulty, start / end location, creator, type, reward, target, title, status and the mission waypoint.
//
#ifndef SWG_CLIENT_GAME_OBJECTSOCIAL_CLIENTMISSIONOBJECT_H
#define SWG_CLIENT_GAME_OBJECTSOCIAL_CLIENTMISSIONOBJECT_H

#include "AutoDeltaVariableCallback.h"
#include "ClientWaypointObject.h"
#include "IntangibleObject.h"
#include "Location.h"
#include "LocationArchive.h"
#include "StringId.h"
#include "StringIdArchive.h"
#include "Waypoint.h"
#include "WaypointArchive.h"
#include "Archive.h"
#include "Unicode.h"
#include "NetworkIdArchive.h"
#include "Watcher.h"

#include <cstdint>
#include <map>
#include <string>

class ClientMissionObject : public IntangibleObject
{
public:
    struct Messages
    {
        struct EnteredMissionBag { typedef ClientMissionObject Payload; };
        struct LeftMissionBag { typedef ClientMissionObject Payload; };
    };

    explicit ClientMissionObject(const SharedObjectTemplate *newTemplate);
    virtual ~ClientMissionObject();

    virtual void containedByModified(const NetworkId &oldValue, const NetworkId &newValue, bool local);

    int getDifficulty() const { return m_difficulty.get(); }                            // +0x2e4
    const StringId &getDescription() const { return m_description.get(); }              // +0x2a0
    const Location &getEndLocation() const { return m_endLocation.get(); }              // +0x2f8
    const Unicode::String &getMissionCreator() const { return m_missionCreator.get(); }   // +0x348
    int getReward() const { return m_reward.get(); }                                     // +0x388
    int getStatus() const { return m_status.get(); }                                     // +0x448
    const Location &getStartLocation() const { return m_startLocation.get(); }          // +0x3a0
    uint32_t getTargetAppearanceCrc() const { return m_targetAppearanceCrc.get(); }     // +0x3f0
    const std::string &getTargetName() const { return m_targetName.get(); }             // +0x464
    const StringId &getTitle() const { return m_title.get(); }                           // +0x404
    unsigned int getType() const { return m_missionType.get(); }                         // +0x36c
    const Waypoint &getWaypoint() const { return m_waypoint.get(); }                     // +0x488
    ClientWaypointObject *getLocalWaypoint() const { return m_localWaypoint.getPointer(); }
    void setLocalWaypoint(ClientWaypointObject *waypoint) { m_localWaypoint = waypoint; }

    bool isSpaceMission() const;
    bool isDuty() const;
    void updateName();
    void movedFromMissionBag();

    static void applyDeferredMissionObjectProcessing();

    // The icon (appearance path) the type change callback selects for a mission type crc; the destroy icon for a type without one
    static const char *getTypeAppearancePath(uint32_t missionTypeCrc);
    // CrcLowerString::calculateCrc of a mission type name ("destroy", "space_survival" ...), the values of the globals
    static uint32_t getTypeCrc(const char *typeName);

    // the callback classes (vtable "H" = int, "I" = unsigned int, Waypoint)
    struct Callbacks
    {
        struct StatusChange { void modified(ClientMissionObject &target, const int &oldValue, const int &newValue, bool local); };
        struct TypeChange { void modified(ClientMissionObject &target, const unsigned int &oldValue, const unsigned int &newValue, bool local); };
        struct WaypointChange { void modified(ClientMissionObject &target, const Waypoint &oldValue, const Waypoint &newValue, bool local); };
    };

private:
    ClientMissionObject(const ClientMissionObject &);
    ClientMissionObject &operator=(const ClientMissionObject &);

    static void addDeferredMissionObject(ClientMissionObject *mission, const NetworkId &newValue);

    Archive::AutoDeltaVariable<StringId> m_description;                                                                      // +0x2a0
    Archive::AutoDeltaVariable<int> m_difficulty;                                                                            // +0x2e4
    Archive::AutoDeltaVariable<Location> m_endLocation;                                                                      // +0x2f8
    Archive::AutoDeltaVariable<Unicode::String> m_missionCreator;                                                            // +0x348
    Archive::AutoDeltaVariableCallback<unsigned int, Callbacks::TypeChange, ClientMissionObject> m_missionType;              // +0x36c
    Archive::AutoDeltaVariable<int> m_reward;                                                                                // +0x388
    Archive::AutoDeltaVariable<Location> m_startLocation;                                                                    // +0x3a0
    Archive::AutoDeltaVariable<uint32_t> m_targetAppearanceCrc;                                                              // +0x3f0
    Archive::AutoDeltaVariable<StringId> m_title;                                                                            // +0x404
    Archive::AutoDeltaVariableCallback<int, Callbacks::StatusChange, ClientMissionObject> m_status;                          // +0x448
    Archive::AutoDeltaVariable<std::string> m_targetName;                                                                    // +0x464
    Archive::AutoDeltaVariableCallback<Waypoint, Callbacks::WaypointChange, ClientMissionObject> m_waypoint;                 // +0x488
    Watcher<ClientWaypointObject> m_localWaypoint;                                                                           // +0x514
};

#endif
