// W2303World.h -- TEST-ONLY objects of the world tests: a creature, a ship, a group object made from a baseline package (members and the ships they sit in) and the Core3 delta that
// gives a creature its group.  The environment (object hooks, the factories of the creature, ship and group classes, the slot definitions) is the test's.
#ifndef SWG_TESTS_W23_03_WORLD_H
#define SWG_TESTS_W23_03_WORLD_H

#include "W1703Support.h"
#include "W2303Support.h"

#include "Archive.h"
#include "BaselineMessages.h"
#include "ByteStream.h"
#include "ClientCreatureObjectTemplate.h"
#include "ClientGroupObjectTemplate.h"
#include "ClientObject.h"
#include "ClientObjectTemplate.h"
#include "ClientShipObjectTemplate.h"
#include "CreatureObject.h"
#include "GroupObject.h"
#include "ShipObject.h"
#include "UniverseObject.h"

#include <cstdint>
#include <string>
#include <vector>

namespace W2303World
{
    inline CreatureObject *makeCreature(int64_t id, const char *name, const Vector &position)
    {
        ClientCreatureObjectTemplate *const t = new ClientCreatureObjectTemplate("object/creature/test/shared_w23_03.iff");
        CreatureObject *const creature = dynamic_cast<CreatureObject *>(t->createObject());
        creature->setNetworkId(NetworkId(id));
        creature->setObjectName(W2303Test::W(name));
        creature->setPosition_p(position);
        return creature;
    }

    inline ShipObject *makeShip(int64_t id, const char *name, const Vector &position)
    {
        ClientShipObjectTemplate *const t = new ClientShipObjectTemplate("object/ship/test/shared_ship.iff");
        ShipObject *const ship = dynamic_cast<ShipObject *>(t->createObject());
        ship->setNetworkId(NetworkId(id));
        ship->setObjectName(W2303Test::W(name));
        ship->setPosition_p(position);
        return ship;
    }

    // the group object from a baseline package (members, ship formation members as (ship, slot), name, level, formation crc, loot master, loot rule)
    inline size_t basePackageCount(ClientObject &base, uint8_t packageId, Archive::ByteStream &bytes)
    {
        const Archive::AutoDeltaByteStream *pkg = base.getPackage(packageId);
        Archive::ByteStream tmp;
        pkg->pack(tmp);
        bytes.put(tmp.getBuffer() + 2, tmp.getSize() - 2);
        return pkg->getVariableCount();
    }

    struct Member { int64_t id; const char *name; };
    struct ShipSlot { int64_t ship; int slot; };

    inline GroupObject *makeGroup(int64_t groupId, const std::vector<Member> &members, const std::vector<ShipSlot> &ships)
    {
        ClientObjectTemplate *const plain = new ClientObjectTemplate("object/test/shared_unit.iff");
        UniverseObject *const universe = new UniverseObject(plain);
        ClientGroupObjectTemplate *const gt = new ClientGroupObjectTemplate("object/group/shared_group_object.iff");
        GroupObject *const g = dynamic_cast<GroupObject *>(gt->createObject());
        g->setNetworkId(NetworkId(groupId));
        Archive::ByteStream s;
        const size_t base = basePackageCount(*universe, ClientObject::PI_sharedNp, s);
        Archive::ByteStream pkg;
        Archive::put(pkg, static_cast<uint16_t>(base + 7));
        pkg.put(s.getBuffer(), s.getSize());
        Archive::put(pkg, static_cast<uint32_t>(members.size()));
        Archive::put(pkg, static_cast<uint32_t>(members.size()));
        for (size_t i = 0; i < members.size(); ++i)
        {
            Archive::put(pkg, NetworkId(members[i].id));
            Archive::put(pkg, std::string(members[i].name));
        }
        Archive::put(pkg, static_cast<uint32_t>(ships.size()));
        Archive::put(pkg, static_cast<uint32_t>(ships.size()));
        for (size_t i = 0; i < ships.size(); ++i)
        {
            Archive::put(pkg, NetworkId(ships[i].ship));
            Archive::put(pkg, static_cast<int32_t>(ships[i].slot));
        }
        Archive::put(pkg, std::string("The Wing"));
        Archive::put(pkg, static_cast<int16_t>(10));
        Archive::put(pkg, static_cast<uint32_t>(0));
        Archive::put(pkg, NetworkId(members.empty() ? 0 : members[0].id));
        Archive::put(pkg, static_cast<uint32_t>(0));
        g->beginBaselines();
        Archive::ReadIterator ri = pkg.begin();
        g->applyBaselines(ClientObject::PI_sharedNp, ri);
        return g;
    }

    // CreatureObjectDeltaMessage6: the group variable (update 6 of the shared_np package)
    inline void setGroupOf(CreatureObject &creature, int64_t groupId)
    {
        const uint32_t kCREO = 0x4352454F;
        W1703::Core3Delta d(static_cast<uint64_t>(creature.getNetworkId().getValue()), kCREO, 6);
        d.startUpdate(0x06);
        d.insertLong(static_cast<uint64_t>(groupId));
        d.close();
        const Archive::ByteStream bytes = d.stream();
        Archive::ReadIterator ri = bytes.begin();
        const DeltasMessage message(ri);
        creature.applyDeltas(message.getPackageId(), message.getPayload());
    }
}

#endif
