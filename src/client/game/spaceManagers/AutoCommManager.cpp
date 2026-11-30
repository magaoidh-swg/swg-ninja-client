// AutoCommManager.cpp -- see AutoCommManager.h.
#include "AutoCommManager.h"

#include "Appearance.h"
#include "ClientCommandQueue.h"
#include "CrcStrings.h"
#include "CreatureObject.h"
#include "Crc.h"
#include "GameObjectTypes.h"
#include "ShipObject.h"
#include "SpaceManagersExternals.h"
#include "Transform.h"
#include "X87Precision.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace
{
    typedef double D;
    inline float F(double v) { return static_cast<float>(v); }

    // GameObjectTypes' name table maps 0x20000003 to "ship_station"; the original looks the name up in it.  The table is not part of this
    // code base, so the one entry this manager asks for is written here.
    const char *const cs_shipStationTypeName = "ship_station";
    const uint32_t cs_shipStationType = 0x20000003u;
    bool lookupGameObjectType(const char *name, uint32_t &type)
    {
        if (std::strcmp(name, cs_shipStationTypeName) == 0)                        // the name compare against the table entry
        {
            type = cs_shipStationType;
            return true;
        }
        return false;
    }

    const float cs_radiusSquared = 6400.0f;                                         // 0x45c80000
    const float cs_leaveFactor = 1.5f;

    uint32_t s_commandCrc = Crc::calculate("comm");
    float s_interval = 1.0f;
    float s_timer = 0.0f;
    std::set<NetworkId> s_stations;
    AutoCommManager::Entry s_last;
    AutoCommManager::EntryList s_entries;
    bool s_inRange = false;
    bool s_typeLooked = false;
    uint32_t s_shipStationType = 0;
    int s_commandsSent = 0;

    // the squared distance as the x87 code forms it: the three differences, then z*z + y*y + x*x (each step rounded to the precision control, in the x87's exponent
    // range: the square of a tiny difference stays above zero there)
    double distanceSquared(const Vector &a, const Vector &b)
    {
        X87::Rounder r;
        const double dx = r.full(D(a.x) - b.x);
        const double dy = r.full(D(a.y) - b.y);
        const double dz = r.full(D(a.z) - b.z);
        return r.full(r.full(r.full(dz * dz) + r.full(dy * dy)) + r.full(dx * dx));
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
AutoCommManager::Entry::Entry() : position_w(0.0f, 0.0f, 0.0f), radiusSquared(0.0f), id(NetworkId::cms_invalid) {}

AutoCommManager::Entry::Entry(const NetworkId &station, const Vector &position) : position_w(position), radiusSquared(cs_radiusSquared), id(station) {}

// fcomp + `test ah, 0x41; jp`: true when the squared distance is below or equal to the radius (false when unordered)
bool AutoCommManager::Entry::isWithinRange(const Vector &position) const
{
    const double d2 = distanceSquared(position_w, position);
    return d2 <= static_cast<double>(radiusSquared);
}

// fld radius; fmul 1.5; fcompp + `test ah, 1; jne`: C0 (radius * 1.5 below the squared distance, or unordered) answers false
bool AutoCommManager::Entry::isWithinLeaveRange(const Vector &position) const
{
    X87::Rounder r;
    const double d2 = distanceSquared(position_w, position);
    const double limit = r.full(D(radiusSquared) * cs_leaveFactor);
    return limit >= d2;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void AutoCommManager::registerStation(ShipObject &ship)
{
    if (!s_typeLooked)
    {
        lookupGameObjectType(cs_shipStationTypeName, s_shipStationType);
        s_typeLooked = true;
    }
    if (!GameObjectTypes::isTypeOf(static_cast<unsigned int>(ship.getGameObjectType()), s_shipStationType))
        return;

    const Appearance *const appearance = ship.getAppearance();                     // +0x28 (the original calls through it without a test)
    if (!appearance)
        return;
    int index = 1;
    char name[32];
    std::snprintf(name, sizeof(name), "autocomm%02i", index);
    Transform hardpoint;                                                           // the identity the original sets up before the first lookup
    bool found = appearance->findHardpoint(ConstCharCrcString(name), hardpoint);   // vtable +0x38
    while (found)
    {
        // the hardpoint's translation (+0x0c / +0x1c / +0x2c) through the ship's world transform
        const Vector position_w = ship.getTransform_o2w().rotateTranslate_l2p(hardpoint.getPosition_p());
        s_entries.push_back(Entry(ship.getNetworkId(), position_w));               // push_back
        ++index;
        std::snprintf(name, sizeof(name), "autocomm%02i", index);
        found = appearance->findHardpoint(ConstCharCrcString(name), hardpoint);
    }
    s_stations.insert(ship.getNetworkId());                                        // only a station with at least one hardpoint is remembered
}

// the id leaves the set (equal_range, the distance, erase); when it was there, every entry of the station leaves the
// vector (remove_if keeps the order of the others, then the tail is destroyed)
void AutoCommManager::unregisterStation(const ShipObject &ship)
{
    const NetworkId id = ship.getNetworkId();
    if (s_stations.erase(id) == 0)
        return;
    s_entries.erase(std::remove_if(s_entries.begin(), s_entries.end(), [&id](const Entry &e) { return e.id == id; }), s_entries.end());
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// the decision part: fld timer; fadd elapsed; fst timer; fcomp interval -- below the interval nothing else happens.  Otherwise the timer restarts; without a
// piloting player the flag goes down.  The flag of the last frame is kept in a register (bl) before the leave test can clear it: entering a station sends "comm" only
// when the flag was down at the start of this test.
NetworkId AutoCommManager::step(float elapsedTime, bool piloting, const Vector &position_w)
{
    X87::Rounder r;
    const double sum = r(D(s_timer) + elapsedTime);
    s_timer = F(sum);
    if (sum < static_cast<double>(s_interval))
        return NetworkId::cms_invalid;
    s_timer = 0.0f;
    if (!piloting)
    {
        s_inRange = false;
        return NetworkId::cms_invalid;
    }
    const bool wasInRange = s_inRange;
    if (wasInRange && !s_last.isWithinLeaveRange(position_w))
        s_inRange = false;
    for (EntryList::const_iterator i = s_entries.begin(); i != s_entries.end(); ++i)
    {
        if (!i->isWithinRange(position_w))
            continue;
        const NetworkId target = wasInRange ? NetworkId::cms_invalid : i->getId();
        s_inRange = true;
        s_last = *i;
        return target;
    }
    return NetworkId::cms_invalid;
}

// Game::getPlayerCreature, CreatureObject::hasState (0x1d, then 0x21), the creature's world position (+0x0c / +0x1c /
// +0x2c); on entering a station ClientCommandQueue::enqueueCommand(crc "comm", station, empty string, false, 0)
void AutoCommManager::update(float elapsedTime)
{
    CreatureObject *const player = SpaceManagersExternals::hooks().getPlayerCreature();
    const bool piloting = player && (player->hasState(0x1d) || player->hasState(0x21));
    const Vector position_w = piloting ? player->getTransform_o2w().getPosition_p() : Vector(0.0f, 0.0f, 0.0f);
    const NetworkId target = step(elapsedTime, piloting, position_w);
    if (target != NetworkId::cms_invalid)
    {
        ClientCommandQueue::enqueueCommand(s_commandCrc, target, Unicode::String(), false, 0);
        ++s_commandsSent;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
const AutoCommManager::EntryList &AutoCommManager::getEntries() { return s_entries; }
const std::set<NetworkId> &AutoCommManager::getStations() { return s_stations; }
bool AutoCommManager::getInRange() { return s_inRange; }
const AutoCommManager::Entry &AutoCommManager::getLastEntry() { return s_last; }
float AutoCommManager::getTimer() { return s_timer; }
float AutoCommManager::getInterval() { return s_interval; }
uint32_t AutoCommManager::getCommandCrc() { return s_commandCrc; }
int AutoCommManager::getCommandsSent() { return s_commandsSent; }

void AutoCommManager::setStateForTesting(float timer, bool inRange, const Entry &last, const EntryList &entries)
{
    s_timer = timer;
    s_inRange = inRange;
    s_last = last;
    s_entries = entries;
}

void AutoCommManager::reset()
{
    s_timer = 0.0f;
    s_inRange = false;
    s_last = Entry();
    s_entries.clear();
    s_stations.clear();
    s_commandsSent = 0;
}
