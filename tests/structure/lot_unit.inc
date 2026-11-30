// lot_unit.inc -- behaviour tests of StructureFootprint, LotManager and the two lot notifications (part of structure_unit_test.cpp).  Expectations derive from
// the behaviour of the original (see the headers) and from two real footprint files of the client install (their bytes are quoted below).

namespace lotunit
{
    std::vector<uint8_t> bytesOf(const char *s, size_t n) { return std::vector<uint8_t>(reinterpret_cast<const uint8_t *>(s), reinterpret_cast<const uint8_t *>(s) + n); }

    // footprint/installation/base/shared_installation_base.sfp (76 bytes): 3 x 3, pivot (1,1), tolerances 3.0 / 2.0, rows HHH / HFH / HHH
    const char kInstallationBase[] =
        "FORM\x00\x00\x00" "DFOOTFORM\x00\x00\x00" "80000INFO\x00\x00\x00\x18\x03\x00\x00\x00\x03\x00\x00\x00\x01\x00\x00\x00\x01\x00\x00\x00\x00\x00@@\x00\x00\x00@"
        "PRNT\x00\x00\x00\x0c" "HHH\x00HFH\x00HHH\x00";
    // footprint/building/player/shared_player_house_tatooine_large_style_01.sfp (120 bytes): 6 x 8, pivot (2,4), tolerances 8.0 / 8.0
    const char kPlayerHouse[] =
        "FORM\x00\x00\x00p" "FOOTFORM\x00\x00\x00" "d0000INFO\x00\x00\x00\x18\x06\x00\x00\x00\x08\x00\x00\x00\x02\x00\x00\x00\x04\x00\x00\x00\x00\x00\x00" "A\x00\x00\x00" "A"
        "PRNT\x00\x00\x00" "8.HHH..\x00.HFH..\x00HHFHHH\x00HFFFFH\x00HFFFFH\x00HFFFFH\x00HFFFFH\x00HHHHHH\x00";

    uint32_t floatBitsOf(float f) { uint32_t v; std::memcpy(&v, &f, 4); return v; }
    // FORM FOOT { FORM 0000 { INFO, PRNT } }
    std::vector<uint8_t> makeFile(int w, int h, int px, int pz, float hardTol, float structTol, const std::vector<std::string> &rows)
    {
        std::vector<uint8_t> info, prnt;
        auto le32 = [](std::vector<uint8_t> &v, uint32_t x) { for (int i = 0; i < 4; ++i) v.push_back(static_cast<uint8_t>(x >> (8 * i))); };
        auto be32 = [](std::vector<uint8_t> &v, uint32_t x) { for (int i = 3; i >= 0; --i) v.push_back(static_cast<uint8_t>(x >> (8 * i))); };
        le32(info, static_cast<uint32_t>(w)); le32(info, static_cast<uint32_t>(h)); le32(info, static_cast<uint32_t>(px)); le32(info, static_cast<uint32_t>(pz));
        le32(info, floatBitsOf(hardTol)); le32(info, floatBitsOf(structTol));
        for (size_t i = 0; i < rows.size(); ++i) { prnt.insert(prnt.end(), rows[i].begin(), rows[i].end()); prnt.push_back(0); }
        std::vector<uint8_t> inner, foot, file;
        inner.insert(inner.end(), {'0', '0', '0', '0', 'I', 'N', 'F', 'O'}); be32(inner, static_cast<uint32_t>(info.size())); inner.insert(inner.end(), info.begin(), info.end());
        inner.insert(inner.end(), {'P', 'R', 'N', 'T'}); be32(inner, static_cast<uint32_t>(prnt.size())); inner.insert(inner.end(), prnt.begin(), prnt.end());
        foot.insert(foot.end(), {'F', 'O', 'O', 'T', 'F', 'O', 'R', 'M'}); be32(foot, static_cast<uint32_t>(inner.size())); foot.insert(foot.end(), inner.begin(), inner.end());
        file.insert(file.end(), {'F', 'O', 'R', 'M'}); be32(file, static_cast<uint32_t>(foot.size())); file.insert(file.end(), foot.begin(), foot.end());
        return file;
    }

    struct FakeTerrain : public LotManager::TerrainQueries
    {
        FakeTerrain() : waterX(1000000), extentMissing(false), box(AxialBox()) {}
        virtual int calculateChunkX(const Vector &p) const { return static_cast<int>(std::floor(p.x / 8.0f)); }
        virtual int calculateChunkZ(const Vector &p) const { return static_cast<int>(std::floor(p.z / 8.0f)); }
        virtual bool getWater(int x, int) const { return x == waterX; }
        virtual const BoxExtent *getChunkExtent(const Vector &, bool force) const
        {
            ++requests;
            lastForce = force;
            return extentMissing ? 0 : &box;
        }
        int waterX;
        bool extentMissing;
        BoxExtent box;
        mutable int requests = 0;
        mutable bool lastForce = false;
    };

    class CountingNoBuild : public NoBuildNotification
    {
    public:
        CountingNoBuild() : adds(0) {}
        virtual void addToWorld(Object &object) const
        {
            ++adds;
            NoBuildNotification::addToWorld(object, 6.0f);
        }
        mutable int adds;
    };

    void testStructureFootprint()
    {
        std::printf("-- StructureFootprint\n");
        StructureFootprint def;
        CHECK_EQ(def.getWidth(), 1);
        CHECK_EQ(def.getHeight(), 1);
        CHECK_EQ(def.getPivotX(), 0);
        CHECK_EQ(def.getPivotZ(), 0);
        CHECK_EQ(def.getLotType(0, 0), LT_structure);
        CHECK_EQ(def.getStructureReservationTolerance(), 1.0f);
        CHECK_EQ(def.getHardReservationTolerance(), 1.0f);
        CHECK_EQ(def.getNumberOfReservations(), 1);
        CHECK_EQ(def.getNumberOfHardReservations(), 0);
        CHECK_EQ(def.getNumberOfStructureReservations(), 1);

        StructureFootprint base;
        {
            Iff iff(bytesOf(kInstallationBase, sizeof(kInstallationBase) - 1));
            base.load(iff);
        }
        CHECK_EQ(base.getWidth(), 3);
        CHECK_EQ(base.getHeight(), 3);
        CHECK_EQ(base.getPivotX(), 1);
        CHECK_EQ(base.getPivotZ(), 1);
        CHECK_EQ(base.getHardReservationTolerance(), 3.0f);
        CHECK_EQ(base.getStructureReservationTolerance(), 2.0f);
        CHECK_EQ(base.getNumberOfReservations(), 9);
        CHECK_EQ(base.getNumberOfHardReservations(), 8);
        CHECK_EQ(base.getNumberOfStructureReservations(), 1);
        for (int z = 0; z < 3; ++z)
            for (int x = 0; x < 3; ++x)
                CHECK_EQ(base.getLotType(x, z), (x == 1 && z == 1) ? LT_structure : LT_hard);
        CHECK_EQ(base.getLotType(3, 0), LT_illegal);   // outside: this implementation answers illegal
        CHECK_EQ(base.getLotType(0, -1), LT_illegal);
        // borders: only structure cells have any; the centre of the base is surrounded by hard cells
        bool t = false, b = false, l = false, r = false;
        base.getBorder(1, 1, t, b, l, r);
        CHECK(t && b && l && r);
        base.getBorder(0, 0, t, b, l, r);
        CHECK(!t && !b && !l && !r);

        StructureFootprint house;
        {
            Iff iff(bytesOf(kPlayerHouse, sizeof(kPlayerHouse) - 1));
            house.load(iff);
        }
        CHECK_EQ(house.getWidth(), 6);
        CHECK_EQ(house.getHeight(), 8);
        CHECK_EQ(house.getPivotX(), 2);
        CHECK_EQ(house.getPivotZ(), 4);
        // rows: ".HHH..", ".HFH..", "HHFHHH", "HFFFFH" x4, "HHHHHH"
        CHECK_EQ(house.getLotType(0, 0), LT_nothing);
        CHECK_EQ(house.getLotType(1, 0), LT_hard);
        CHECK_EQ(house.getLotType(2, 1), LT_structure);
        CHECK_EQ(house.getLotType(3, 3), LT_structure);
        CHECK_EQ(house.getLotType(5, 7), LT_hard);
        CHECK_EQ(house.getNumberOfStructureReservations(), 18);   // 1 + 1 + 4 * 4
        CHECK_EQ(house.getNumberOfHardReservations(), 24);
        CHECK_EQ(house.getNumberOfReservations(), house.getNumberOfHardReservations() + house.getNumberOfStructureReservations());

        // 'f' is a structure cell, any other character a hard cell, '.' nothing
        {
            StructureFootprint mixed;
            Iff iff(makeFile(4, 2, 0, 0, 5.0f, 6.0f, std::vector<std::string>({"f.xZ", "Ff.9"})));
            mixed.load(iff);
            CHECK_EQ(mixed.getLotType(0, 0), LT_structure);
            CHECK_EQ(mixed.getLotType(1, 0), LT_nothing);
            CHECK_EQ(mixed.getLotType(2, 0), LT_hard);
            CHECK_EQ(mixed.getLotType(3, 0), LT_hard);
            CHECK_EQ(mixed.getLotType(0, 1), LT_structure);
            CHECK_EQ(mixed.getLotType(1, 1), LT_structure);
            CHECK_EQ(mixed.getLotType(2, 1), LT_nothing);
            CHECK_EQ(mixed.getLotType(3, 1), LT_hard);
            CHECK_EQ(mixed.getNumberOfReservations(), 6);
            CHECK_EQ(mixed.getNumberOfStructureReservations(), 3);
            CHECK_EQ(mixed.getNumberOfHardReservations(), 3);
        }
    }

    void testLotManager()
    {
        std::printf("-- LotManager\n");
        // width: ftol(map / chunk), half width: signed division by two
        {
            LotManager a(16384.0f, 8.0f);
            CHECK_EQ(a.getWidth(), 2048);
            LotManager b(1000.5f, 3.0f);
            CHECK_EQ(b.getWidth(), 333);
            CHECK_EQ(b.getLotType(166, 0), LT_illegal);
            CHECK_EQ(b.getLotType(165, 0), LT_nothing);
            CHECK_EQ(b.getLotType(-166, 0), LT_nothing);
            CHECK_EQ(b.getLotType(-167, 0), LT_illegal);
        }

        LotManager lots(16384.0f, 8.0f);
        CHECK_EQ(lots.getLotType(0, 0), LT_nothing);
        CHECK_EQ(lots.getLotType(1024, 0), LT_illegal);
        CHECK_EQ(lots.getLotType(-1025, 0), LT_illegal);
        CHECK_EQ(lots.getLotType(0, 1024), LT_illegal);

        // a no-build circle: lot centres are (x + 0.5) * 8; the circle sits at the object position with y == 0
        Object *a = new Object;
        a->setPosition_p(Vector(100.0f, 77.0f, 100.0f));
        lots.addNoBuildEntry(*a, 20.0f);
        CHECK_EQ(lots.getNumberOfNoBuildEntries(), 1);
        CHECK_EQ(lots.getLotType(12, 12), LT_illegal);   // centre (100, 100)
        CHECK_EQ(lots.getLotType(14, 12), LT_illegal);   // (116, 100): inside
        CHECK_EQ(lots.getLotType(15, 12), LT_nothing);   // (124, 100): distance 24 > 20
        CHECK_EQ(lots.getLotType(10, 10), LT_nothing);   // (84, 84): distance 22.6 > 20
        CHECK_EQ(lots.getLotType(11, 11), LT_illegal);   // (92, 92): distance 11.3
        lots.removeNoBuildEntry(*a);
        CHECK_EQ(lots.getNumberOfNoBuildEntries(), 0);
        CHECK_EQ(lots.getLotType(12, 12), LT_nothing);
        lots.removeNoBuildEntry(*a);   // an object without an entry: nothing happens

        // a tiny radius is raised to half a meter: the lot whose centre is 0.4 m from the entry is blocked even for a zero radius
        Object *tiny = new Object;
        tiny->setPosition_p(Vector(4.4f, 0.0f, 4.0f));
        lots.addNoBuildEntry(*tiny, 0.0f);
        CHECK_EQ(lots.getLotType(0, 0), LT_illegal);   // lot (0, 0) centre (4, 4): distance 0.4 <= 0.5
        CHECK_EQ(lots.getLotType(1, 0), LT_nothing);
        lots.removeNoBuildEntry(*tiny);
        delete tiny;
        delete a;

        // footprint entries
        StructureFootprint base;
        {
            Iff iff(bytesOf(kInstallationBase, sizeof(kInstallationBase) - 1));
            base.load(iff);
        }
        Object *house = new Object;
        lots.addStructureFootprintEntry(*house, base, 10, 20, RT_0);
        CHECK_EQ(lots.getNumberOfStructureFootprintEntries(), 1);
        // pivot (1,1): the 3 x 3 grid covers x 9..11, z 19..21, all hard / structure cells
        for (int z = 18; z <= 22; ++z)
            for (int x = 8; x <= 12; ++x)
                CHECK_EQ(lots.getLotType(x, z), (x >= 9 && x <= 11 && z >= 19 && z <= 21) ? LT_illegal : LT_nothing);
        lots.addStructureFootprintEntry(*house, base, 50, 50, RT_0);   // the object already has one: the first entry stays
        CHECK_EQ(lots.getNumberOfStructureFootprintEntries(), 1);
        CHECK_EQ(lots.getLotType(50, 50), LT_nothing);
        lots.removeStructureFootprintEntry(*house);
        CHECK_EQ(lots.getNumberOfStructureFootprintEntries(), 0);
        CHECK_EQ(lots.getLotType(10, 20), LT_nothing);

        // a footprint with nothing cells and every rotation: the 6 x 8 house has '.' in its corners
        StructureFootprint houseFootprint;
        {
            Iff iff(bytesOf(kPlayerHouse, sizeof(kPlayerHouse) - 1));
            houseFootprint.load(iff);
        }
        for (int rotation = 0; rotation < 4; ++rotation)
        {
            lots.addStructureFootprintEntry(*house, houseFootprint, 0, 0, static_cast<RotationType>(rotation));
            int illegalCells = 0;
            for (int z = -10; z <= 10; ++z)
                for (int x = -10; x <= 10; ++x)
                    if (lots.getLotType(x, z) == LT_illegal)
                        ++illegalCells;
            // every hard / structure cell of the grid occupies exactly one lot whatever the rotation
            CHECK_EQ(illegalCells, houseFootprint.getNumberOfReservations());
            lots.removeStructureFootprintEntry(*house);
        }
        // RT_0: grid cell (sx, sz) sits at lot (x - pivotX + sx, z - pivotZ + (height - 1 - sz)); the pivot cell (2, 4) is the lot (0, 0)
        lots.addStructureFootprintEntry(*house, houseFootprint, 0, 0, RT_0);
        CHECK_EQ(lots.getLotType(0, 0), LT_illegal);   // grid cell (2, 3): sz = 8 - 1 - (0 - (0 - 4)) = 3, an 'F' cell
        CHECK_EQ(lots.getLotType(-2, 3), LT_nothing);   // grid cell (0, 0) is '.'
        lots.removeStructureFootprintEntry(*house);
        delete house;

        // canPlace(Rectangle2d): the chunk range of the rectangle must be free
        FakeTerrain terrain;
        LotManager::setTerrainQueries(&terrain);
        Object *blocker = new Object;
        blocker->setPosition_p(Vector(100.0f, 0.0f, 100.0f));
        lots.addNoBuildEntry(*blocker, 10.0f);
        CHECK(lots.canPlace(Rectangle2d(200.0f, 200.0f, 230.0f, 230.0f)));
        CHECK(!lots.canPlace(Rectangle2d(90.0f, 90.0f, 110.0f, 110.0f)));
        CHECK(!lots.canPlace(Rectangle2d(-9000.0f, 0.0f, 0.0f, 10.0f)));   // outside the map
        lots.removeNoBuildEntry(*blocker);
        delete blocker;

        // canPlace(footprint): water, missing chunks, growing the box
        AxialBox chunkBox;
        chunkBox.setMin(Vector(0.0f, 2.0f, 0.0f));
        chunkBox.setMax(Vector(8.0f, 2.5f, 8.0f));
        terrain.box.setBox(chunkBox);
        float height = -1.0f;
        CHECK(lots.canPlace(&base, 20, 20, RT_0, height, true));
        CHECK_EQ(height, 2.5f);
        CHECK(terrain.requests == 9 && terrain.lastForce);
        terrain.requests = 0;
        CHECK(lots.canPlace(&base, 20, 20, RT_180, height, false));
        CHECK(!terrain.lastForce);
        terrain.waterX = 20;
        CHECK(!lots.canPlace(&base, 20, 20, RT_0, height, true));
        terrain.waterX = 1000000;
        terrain.extentMissing = true;
        CHECK(!lots.canPlace(&base, 20, 20, RT_0, height, true));
        terrain.extentMissing = false;
        // a footprint on top of a blocked lot
        Object *wall = new Object;
        wall->setPosition_p(Vector(20.0f * 8.0f + 4.0f, 0.0f, 20.0f * 8.0f + 4.0f));
        lots.addNoBuildEntry(*wall, 3.0f);
        CHECK(!lots.canPlace(&base, 20, 20, RT_90, height, true));
        lots.removeNoBuildEntry(*wall);
        delete wall;
        // the chunk boxes are too uneven for the structure tolerance (2.0)
        chunkBox.setMax(Vector(8.0f, 9.0f, 8.0f));
        terrain.box.setBox(chunkBox);
        CHECK(!lots.canPlace(&base, 20, 20, RT_0, height, true));
        LotManager::setTerrainQueries(0);
        CHECK(!lots.canPlace(&base, 20, 20, RT_0, height, true));   // no terrain object: nothing can be placed
    }

    void testNotifications()
    {
        std::printf("-- NoBuildNotification, LotManagerNotification, LotManagerInstall\n");
        ObjectExternals::resetHooks();
        LotManagerInstall::install();
        World::install();
        CHECK(World::getLotManager() != 0);

        CountingNoBuild notification;
        Object *object = new Object;
        object->setPosition_p(Vector(40.0f, 0.0f, 40.0f));
        object->addNotification(notification);
        object->addToWorld();
        CHECK(object->isInWorld());
        CHECK_EQ(notification.adds, 1);
        CHECK_EQ(World::getLotManager()->getNumberOfNoBuildEntries(), 1);
        CHECK_EQ(World::getLotManager()->getLotType(5, 5), LT_illegal);     // (44, 44): distance 5.6 <= 6
        CHECK_EQ(World::getLotManager()->getLotType(8, 5), LT_nothing);     // (68, 44)

        // moving the object removes the entry and adds it again at the new place
        object->setPosition_p(Vector(200.0f, 0.0f, 200.0f));
        CHECK_EQ(notification.adds, 2);
        CHECK_EQ(World::getLotManager()->getNumberOfNoBuildEntries(), 1);
        CHECK_EQ(World::getLotManager()->getLotType(5, 5), LT_nothing);
        CHECK_EQ(World::getLotManager()->getLotType(25, 25), LT_illegal);   // (204, 204)

        // turning it does the same
        object->yaw_o(0.5f);
        CHECK_EQ(notification.adds, 3);
        CHECK_EQ(World::getLotManager()->getNumberOfNoBuildEntries(), 1);

        object->removeFromWorld();
        CHECK_EQ(World::getLotManager()->getNumberOfNoBuildEntries(), 0);
        // an object that is not in the world is not re-added by a move
        object->setPosition_p(Vector(0.0f, 0.0f, 0.0f));
        CHECK_EQ(notification.adds, 3);
        object->removeNotification(notification);
        delete object;
        World::remove();
    }
}
