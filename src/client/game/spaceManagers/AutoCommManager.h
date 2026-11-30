// AutoCommManager.h -- the automatic station comm of a piloted ship: every space station ("ship_station" game object type) registers the positions of its
// "autocomm01", "autocomm02" ... hardpoints when its baselines end; once a second the player's piloted ship is tested against them, and on entering the 80 m sphere
// of one the client enqueues the "comm" command for that station (the server answers with the station's comm window).  The flag set on entering is cleared when
// the ship leaves the sphere of the remembered station (dist^2 above 1.5 * 80^2) or the player stops piloting.
//
#ifndef SWG_CLIENT_GAME_SPACEMANAGERS_AUTOCOMMMANAGER_H
#define SWG_CLIENT_GAME_SPACEMANAGERS_AUTOCOMMMANAGER_H

#include "NetworkId.h"
#include "Vector.h"

#include <cstdint>
#include <set>
#include <vector>

class ShipObject;

class AutoCommManager
{
public:
    struct Entry
    {
        Entry();
        Entry(const NetworkId &station, const Vector &position_w);
        bool isWithinRange(const Vector &position_w) const;         // dist^2 <= radiusSquared
        bool isWithinLeaveRange(const Vector &position_w) const;    // dist^2 <= radiusSquared * 1.5
        const NetworkId &getId() const { return id; }

        Vector position_w;                                          // +0x00
        float radiusSquared;                                        // +0x0c
        NetworkId id;                                               // +0x10
    };
    typedef std::vector<Entry> EntryList;

    static void registerStation(ShipObject &ship);
    static void unregisterStation(const ShipObject &ship);
    static void update(float elapsedTime);

    // The once-a-second test of on decided inputs: `piloting` = the player creature exists and has the state pilotingShip (0x1d) or pilotingPobShip (0x21)
    // `position_w` = the creature's world position.  Returns the station whose "comm" command is to be sent (invalid: none).  update() is this plus the inputs and the
    // command; the tests drive it directly.
    static NetworkId step(float elapsedTime, bool piloting, const Vector &position_w);

    // test support and diagnostics
    static const EntryList &getEntries();
    static const std::set<NetworkId> &getStations();
    static bool getInRange();
    static const Entry &getLastEntry();
    static float getTimer();
    static float getInterval();
    static uint32_t getCommandCrc();
    static void setStateForTesting(float timer, bool inRange, const Entry &last, const EntryList &entries);
    static void reset();
    static int getCommandsSent();
};

#endif
