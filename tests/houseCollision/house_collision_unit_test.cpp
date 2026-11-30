// house_collision_unit_test.cpp -- the statics inside a player house do not collide with the player.
//
// The original client hands SetupSharedCollision::install an IsPlayerHouseHook (0x4295d0, at 0x42984b of SetupClientGame::install), and
// CollisionProperty::canCollideWith (0x1261550) returns false for a static whose cell belongs to a building the hook calls a player house: the
// player walks through the furniture and crafting stations placed in a house.  Without the hook every such static blocks the player.
// Expectations derive from the original's 0x4295d0: a portal property, a client object, then a ship or a template that derives from the player
// building base (or the faction perk base text, which has no ".iff").
#include "TestHarness.h"

#include "ClientCollisionProperty.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientObjectTemplate.h"
#include "ConfigFile.h"
#include "ObjectNotification.h"
#include "PerThreadData.h"
#include "Property.h"
#include "PropertyId.h"
#include "SetupSharedCollision.h"
#include "WalkSeams.h"

#include <cstdio>
#include <string>

namespace
{
    class QuietNotification : public ObjectNotification
    {
    };

    // a template without a file, with a base template (the DERV of a template file)
    class DerivedTemplate : public ClientObjectTemplate
    {
    public:
        DerivedTemplate(const char *name, const ObjectTemplate *base) : ClientObjectTemplate(name)
        {
            if (base)
                base->addReference();
            setBaseTemplateFromFetch(base);
        }
    };

    // the portal property of a building: what Object::getPortalProperty (0xb245d0) finds
    class FakePortalProperty : public Property
    {
    public:
        explicit FakePortalProperty(Object &owner) : Property(PropertyIds::portalProperty, owner) {}
        virtual ~FakePortalProperty() {}
    };

    // a POB ship: the hook only asks asShipObject whether there is one
    class ShipLikeObject : public ClientObject
    {
    public:
        explicit ShipLikeObject(const SharedObjectTemplate *t) : ClientObject(t) {}
        virtual const ShipObject *asShipObject() const { return reinterpret_cast<const ShipObject *>(this); }
    };

    ClientObject *makeBuilding(const SharedObjectTemplate *t, bool withPortal)
    {
        ClientObject *o = new ClientObject(t);
        if (withPortal)
            o->addProperty(*new FakePortalProperty(*o));
        return o;
    }

    void testHook()
    {
        std::printf("-- ClientCollisionProperty::isPlayerHouse (0x4295d0)\n");
        ClientObjectExternals::resetHooks();
        ClientObjectExternals::hooks().getTangibleNotification = []() -> const ObjectNotification * { static QuietNotification n; return &n; };

        ClientObjectTemplate *playerBase = new ClientObjectTemplate("object/building/base/shared_base_player_building.iff");
        ClientObjectTemplate *buildingBase = new ClientObjectTemplate("object/building/base/shared_base_building.iff");
        DerivedTemplate *house = new DerivedTemplate("object/building/player/shared_player_house_generic_small_style_01.iff",
                                                     new DerivedTemplate("object/building/player/base/shared_base_player_house.iff", playerBase));
        DerivedTemplate *cantina = new DerivedTemplate("object/building/general/shared_cantina_general.iff", buildingBase);
        ClientObjectTemplate *factionBaseNoIff = new ClientObjectTemplate("object/building/faction_perk/base/shared_factional_building_base");
        DerivedTemplate *factionHq = new DerivedTemplate("object/building/faction_perk/hq/shared_hq_s01.iff",
                                                         new ClientObjectTemplate("object/building/faction_perk/base/shared_factional_building_base.iff"));
        DerivedTemplate *factionNoIffChild = new DerivedTemplate("object/building/faction_perk/hq/shared_hq_s02.iff", factionBaseNoIff);

        CHECK(!ClientCollisionProperty::isPlayerHouse(nullptr));

        // a player house: the template derives from the player building base, the building has its portal property
        ClientObject *houseObject = makeBuilding(house, true);
        CHECK(ClientCollisionProperty::isPlayerHouse(houseObject));
        // the base template itself
        ClientObject *baseObject = makeBuilding(playerBase, true);
        CHECK(ClientCollisionProperty::isPlayerHouse(baseObject));
        // without a portal property it is not a building with cells
        ClientObject *houseNoPortal = makeBuilding(house, false);
        CHECK(!ClientCollisionProperty::isPlayerHouse(houseNoPortal));

        // a building of the world (a cantina): its statics collide
        ClientObject *cantinaObject = makeBuilding(cantina, true);
        CHECK(!ClientCollisionProperty::isPlayerHouse(cantinaObject));

        // the faction perk text of the original has no ".iff": a base of that exact name matches, the real ".iff" name does not
        ClientObject *factionHqObject = makeBuilding(factionHq, true);
        CHECK(!ClientCollisionProperty::isPlayerHouse(factionHqObject));
        ClientObject *factionNoIffObject = makeBuilding(factionNoIffChild, true);
        CHECK(ClientCollisionProperty::isPlayerHouse(factionNoIffObject));

        // a POB ship is a house whatever its template
        ShipLikeObject *ship = new ShipLikeObject(cantina);
        ship->addProperty(*new FakePortalProperty(*ship));
        CHECK(ClientCollisionProperty::isPlayerHouse(ship));

        // a plain Object (not a client object) with a portal property
        Object *plain = new Object();
        plain->addProperty(*new FakePortalProperty(*plain));
        CHECK(!ClientCollisionProperty::isPlayerHouse(plain));
    }

    void testInstalled()
    {
        std::printf("-- WalkSeams::installCollision hands the hook to SetupSharedCollision (0x42984b)\n");
        ConfigFile config;
        WalkSeams::installCollision(config);
        CHECK(SetupSharedCollision::isInstalled());
        CHECK(SetupSharedCollision::getIsPlayerHouseHook() ==
              reinterpret_cast<SetupSharedCollision::IsPlayerHouseHook>(&ClientCollisionProperty::isPlayerHouse));
    }
}

int main()
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();   // the ExitChain entries of the collision installs
    testHook();
    testInstalled();
    std::printf("house_collision_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
