// unit_anim.cpp -- GameAnimationMessageCallback known-answer tests.
// The expected event sequences are those of the original (see GameAnimationMessageCallback.h).
#include "ResidualTest.h"

#include "CrcStrings.h"
#include "GameAnimationMessageCallback.h"
#include "Object.h"

#include <cstring>
#include <string>
#include <vector>

namespace
{
    struct Played
    {
        std::string event;
        Object *object;
        const Object *binding;      // nullptr for the three argument form
        std::string hardpoint;
        bool operator==(const Played &o) const { return event == o.event && object == o.object && binding == o.binding && hardpoint == o.hardpoint; }
    };

    struct MockHost : GameAnimationMessageCallback::Host
    {
        std::vector<Played> played;
        bool slottedContainer;
        Object *holdRight;
        bool flag1, flag2;
        int disposition;
        int queryCount;
        bool worldCell;
        int solid;
        bool terrain;
        bool belowWater;
        const char *terrainSurface;
        const char *interiorSurface;
        int addCallbackCalls;

        MockHost() : slottedContainer(true), holdRight(nullptr), flag1(true), flag2(true), disposition(1), queryCount(0), worldCell(true), solid(GameAnimationMessageCallback::SCS_noSolidContact),
                     terrain(true), belowWater(false), terrainSurface(nullptr), interiorSurface(nullptr), addCallbackCalls(0) {}

        bool playEvent(const CrcLowerString &e, Object *o, const CrcLowerString &h) override
        {
            Played p; p.event = e.getString(); p.object = o; p.binding = nullptr; p.hardpoint = h.getString();
            played.push_back(p);
            return true;
        }
        bool playEvent(const CrcLowerString &e, Object *o, const Object *b, const CrcLowerString &h) override
        {
            Played p; p.event = e.getString(); p.object = o; p.binding = b; p.hardpoint = h.getString();
            played.push_back(p);
            return true;
        }
        void getDefenderDisposition(Object &, bool &f1, bool &f2, int &d) override
        {
            ++queryCount;
            f1 = flag1; f2 = flag2; d = disposition;
        }
        bool hasSlottedContainer(Object &) override { return slottedContainer; }
        Object *getObjectInSlot(Object &, const SlotId &) override { return holdRight; }
        bool isInWorldCell(const Object &) override { return worldCell; }
        int getSolidContactSurfaceType(const Object &) override { return solid; }
        bool hasTerrain() override { return terrain; }
        bool isBelowWater(const Object &) override { return belowWater; }
        const char *getTerrainSurfaceType(const Object &) override { return terrainSurface; }
        const char *getInteriorSurfaceType(const Object &) override { return interiorSurface; }
        bool addAnimationCallback(Object &) override { ++addCallbackCalls; return true; }
    };

    void message(MockHost &host, Object *object, const char *name)
    {
        host.played.clear();
        ConstCharCrcString const crcName(name);
        GameAnimationMessageCallback::animationMessageToClientEventCallback(object, crcName);
    }
}

void testGameAnimationMessageCallback()
{
    std::printf("-- GameAnimationMessageCallback\n");
    GameAnimationMessageCallback::resetForTest();
    MockHost host;
    GameAnimationMessageCallback::setHost(&host);
    Object *object = new Object();
    Object *weapon = new Object();

    // getEmbeddedNameWithTrail
    {
        char buffer[16];
        const char *end = nullptr;
        CHK(GameAnimationMessageCallback::getEmbeddedNameWithTrail("hand_l_footstep", buffer, sizeof(buffer), end), "found a trailing '_'");
        CHK(std::string(buffer) == "hand_l" && std::string(end) == "_footstep", "embedded name is the text before the last '_'");
        CHK(!GameAnimationMessageCallback::getEmbeddedNameWithTrail("nounderscore", buffer, sizeof(buffer), end) && end == nullptr, "no '_' -> false");
        char tiny[4];
        CHK(GameAnimationMessageCallback::getEmbeddedNameWithTrail("abcdef_x", tiny, sizeof(tiny), end), "small buffer");
        CHK(std::string(tiny) == "abc", "truncated to size - 1 and terminated");
        CHK(GameAnimationMessageCallback::getEmbeddedNameWithTrail("_x", buffer, sizeof(buffer), end) && buffer[0] == '\0', "leading '_' -> empty name");
    }

    // getSurfaceType
    {
        host.worldCell = false;
        host.interiorSurface = "carpet";
        CHK(std::string(GameAnimationMessageCallback::getSurfaceType(object)) == "carpet", "inside a cell: the environment block's surface type");
        host.interiorSurface = nullptr;
        CHK(GameAnimationMessageCallback::getSurfaceType(object) == nullptr, "inside a cell without a block surface type");
        host.worldCell = true;
        const char *expected[] = { "other", "metal", "stone", "wood" };
        for (int i = 0; i < 4; ++i)
        {
            host.solid = i;
            CHK(std::string(GameAnimationMessageCallback::getSurfaceType(object)) == expected[i], "solid floor surface type");
        }
        host.solid = 4;
        CHK(GameAnimationMessageCallback::getSurfaceType(object) == nullptr, "unknown surface type value");
        host.solid = GameAnimationMessageCallback::SCS_noSurfaceType;
        host.belowWater = true;
        CHK(GameAnimationMessageCallback::getSurfaceType(object) == nullptr, "solid floor without an owner template does not fall back to the terrain");
        host.solid = GameAnimationMessageCallback::SCS_noSolidContact;
        CHK(std::string(GameAnimationMessageCallback::getSurfaceType(object)) == "water", "below water");
        host.belowWater = false;
        host.terrainSurface = "dirt";
        CHK(std::string(GameAnimationMessageCallback::getSurfaceType(object)) == "dirt", "terrain surface properties");
        host.terrainSurface = nullptr;
        CHK(GameAnimationMessageCallback::getSurfaceType(object) == nullptr, "terrain without surface properties");
        host.terrain = false;
        host.belowWater = true;
        CHK(GameAnimationMessageCallback::getSurfaceType(object) == nullptr, "no terrain object");
        host.terrain = true;
        host.belowWater = false;
    }

    // weapon lookup
    {
        CHK(GameAnimationMessageCallback::getDefaultWeaponObject(object) == object, "the default weapon of the 2005 client is the holder");
        host.holdRight = weapon;
        CHK(GameAnimationMessageCallback::getWeaponObject(object) == weapon, "hold-right object");
        host.holdRight = nullptr;
        CHK(GameAnimationMessageCallback::getWeaponObject(object) == object, "no hold-right object -> the default weapon");
        CHK(GameAnimationMessageCallback::getWeaponObject(nullptr) == nullptr, "null holder");
        host.slottedContainer = false;
        host.holdRight = weapon;
        CHK(GameAnimationMessageCallback::getWeaponObject(object) == nullptr, "no slotted container -> null, no fallback to the holder");
        message(host, object, "swing_hold_r");
        CHK(host.played.empty(), "swing_ without a slotted container plays nothing");
        message(host, object, "uswing_hold_r");
        CHK(host.played.size() == 1 && host.played[0].binding == object, "uswing_ uses the holder, no container needed");
        host.slottedContainer = true;
        host.holdRight = nullptr;
    }

    // ---- event_ ----
    {
        message(host, object, "event_burst");
        CHK(host.played.size() == 1 && host.played[0].event == "burst" && host.played[0].object == object && host.played[0].binding == nullptr && host.played[0].hardpoint.empty(), "event_burst -> burst, no hardpoint");
        message(host, object, "event_MixedCase");
        CHK(host.played.size() == 1 && host.played[0].event == "mixedcase", "event names are CrcLowerStrings (lower cased)");
        message(host, object, "event_");
        CHK(host.played.empty(), "'event_' alone (length 6) is too short");
        message(host, object, "Event_x");
        CHK(host.played.empty(), "the prefix test is case sensitive");
        message(host, object, "event_footstep");
        CHK(host.played.size() == 1 && host.played[0].event == "footstep", "footstep without a surface type");
        host.terrainSurface = "dirt";
        message(host, object, "event_FootStep");
        CHK(host.played.size() == 1 && host.played[0].event == "footstep_dirt", "footstep + '_' + surface type (the comparison ignores case)");
        host.terrainSurface = nullptr;
    }

    // ---- hpevent_ ----
    {
        message(host, object, "hpevent_hand_l_flash");
        CHK(host.played.size() == 1 && host.played[0].event == "flash" && host.played[0].hardpoint == "hand_l", "hpevent_<hardpoint>_<event>");
        host.worldCell = false;
        host.interiorSurface = "tile";
        message(host, object, "hpevent_foot_r_footstep");
        CHK(host.played.size() == 1 && host.played[0].event == "footstep_tile" && host.played[0].hardpoint == "foot_r", "hardpoint footstep with an interior surface");
        host.worldCell = true;
        host.interiorSurface = nullptr;
        message(host, object, "hpevent_noseparator");
        CHK(host.played.empty(), "no '_' after the prefix -> malformed, nothing played");
        message(host, object, "hpevent_");
        CHK(host.played.empty(), "'hpevent_' alone (length 8) is too short");
    }

    // ---- swing_ / uswing_ ----
    {
        host.holdRight = weapon;
        message(host, object, "swing_hand_r");
        CHK(host.played.size() == 1 && host.played[0].event == "swing" && host.played[0].object == object && host.played[0].binding == weapon && host.played[0].hardpoint == "hand_r", "swing_ -> swing on the hold-right weapon");
        message(host, object, "uswing_fist_l");
        CHK(host.played.size() == 1 && host.played[0].event == "swing" && host.played[0].binding == object && host.played[0].hardpoint == "fist_l", "uswing_ -> swing on the default weapon (the holder)");
        host.holdRight = nullptr;
        message(host, object, "swing_hand_r");
        CHK(host.played.size() == 1 && host.played[0].binding == object, "swing_ without a hold-right object uses the holder");
        message(host, object, "swing_");
        CHK(host.played.empty(), "'swing_' alone is too short");
        message(host, object, "swing_x");
        CHK(host.played.size() == 1 && host.played[0].hardpoint == "x", "one character hardpoint");
        std::string longName = "swing_" + std::string(300, 'a');
        message(host, object, longName.c_str());
        CHK(host.played.size() == 1 && host.played[0].hardpoint.size() == 127, "hardpoint names are cut to 127 characters");
    }

    // ---- hit_ / uhit_ ----
    {
        host.holdRight = weapon;
        const int dispositions[] = { 0, 1, 2, 3, 4, 5, 8 };
        for (size_t i = 0; i < sizeof(dispositions) / sizeof(dispositions[0]); ++i)
        {
            host.disposition = dispositions[i];
            host.queryCount = 0;
            message(host, object, "hit_hand_r");
            bool const expectHit = dispositions[i] == 1 || dispositions[i] == 2 || dispositions[i] == 4;
            CHK(host.queryCount == 1, "the playback query runs once");
            CHK(host.played.size() == (expectHit ? 1u : 0u), "hit_ plays only for disposition 1, 2, 4");
            if (expectHit)
                CHK(host.played[0].event == "hit" && host.played[0].binding == weapon && host.played[0].hardpoint == "hand_r", "hit_ event");
            message(host, object, "uhit_fist_l");
            CHK(host.played.size() == (expectHit ? 1u : 0u), "uhit_ plays only for disposition 1, 2, 4");
            if (expectHit)
                CHK(host.played[0].event == "hit" && host.played[0].binding == object && host.played[0].hardpoint == "fist_l", "uhit_ event on the default weapon");
        }
        host.disposition = 1;
        host.flag1 = false;
        message(host, object, "hit_hand_r");
        CHK(host.played.empty(), "hit_ needs the first flag");
        message(host, object, "uhit_fist_l");
        CHK(host.played.size() == 1, "uhit_ ignores the flags");
        host.flag1 = true;
        host.flag2 = false;
        message(host, object, "hit_hand_r");
        CHK(host.played.empty(), "hit_ needs the second flag");
        host.flag2 = true;
        message(host, object, "hit_");
        CHK(host.played.empty(), "'hit_' alone is too short");
        message(host, object, "uhit_");
        CHK(host.played.empty(), "'uhit_' alone is too short");
        message(host, object, "something_else");
        CHK(host.played.empty(), "unknown message");
    }

    // ---- install / addCallback ----
    {
        GameAnimationMessageCallback::install();
        CHK(!GameAnimationMessageCallback::getLogAnimationEvents(), "log flag defaults to false");
        CHK(GameAnimationMessageCallback::getHoldRightSlotId() == SlotId::invalid, "no SlotIdManager -> invalid slot ids");
        GameAnimationMessageCallback::addCallback(*object);
        CHK(host.addCallbackCalls == 1, "addCallback goes to the appearance's animation resolver");
    }

    GameAnimationMessageCallback::resetForTest();
    delete object;
    delete weapon;
}
