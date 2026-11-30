// space_visuals_unit_test -- behaviour tests of src/client/game/spaceVisuals that need no client install.
// Expected values are derived by hand from the documented behaviour of the original (see the comments in the headers).
//   NebulaVisualQuad (fields), its UV table; NebulaVisualQuadShaderGroup sphere / sort / range;
//   ZoneMapObject coordinate maps and the membrane setters; ZoneMapSpaceStationTable; the SpaceVisualsExternals defaults.
#include "TestHarness.h"

#include "DustAppearance.h"
#include "AppearanceTemplateList.h"
#include "CellProperty.h"
#include "CustomizationData.h"
#include "RenderWorld.h"
#include "Random.h"
#include "Fatal.h"
#include "ObjectExternals.h"
#include "NoRenderAppearance.h"
#include "MemoryBlockManager.h"
#include "NebulaVisualQuad.h"
#include "NebulaVisualQuadShaderGroup.h"
#include "PerThreadData.h"
#include "SpaceVisualsExternals.h"
#include "Transform.h"
#include "ZoneMapObject.h"
#include "ZoneMapSpaceStationTable.h"

#include <cmath>
#include <vector>
#include <new>
#include <cstdio>
#include <cstring>

#define CHECK_NEAR(a, b, eps) CHECK(std::fabs(static_cast<double>(a) - static_cast<double>(b)) <= static_cast<double>(eps))

namespace
{
    bool nrExists(const char *) { return true; }
    bool nrRead(const char *, std::vector<uint8_t> &data)
    {
        static const uint8_t nrnd[12] = { 0x46, 0x4f, 0x52, 0x4d, 0, 0, 0, 4, 0x4e, 0x52, 0x4e, 0x44 };   // FORM NRND
        data.assign(nrnd, nrnd + 12);
        return true;
    }
    bool nrLogging() { return false; }
    void nrTouch(const char *) {}
}
namespace
{
    VectorArgb cols[4] = { VectorArgb(1, 0.1f, 0.2f, 0.3f), VectorArgb(1, 0.4f, 0.5f, 0.6f), VectorArgb(1, 0.7f, 0.8f, 0.9f), VectorArgb(0.5f, 0, 0, 0) };

    void testQuad()
    {
        NebulaVisualQuad::install();
        NebulaVisualQuad *q = new NebulaVisualQuad(Vector(1, 2, 3), 4.0f, cols, 2, Vector(0.25f, 0.5f, 0.75f), true);
        CHECK(q->getSphere().getCenter().x == 1.0f && q->getSphere().getCenter().y == 2.0f && q->getSphere().getCenter().z == 3.0f);
        CHECK(q->getSphere().getRadius() == 4.0f);
        CHECK(q->isOriented());
        CHECK_EQ(q->getStyle(), 2);
        CHECK(q->getRotation().y == 0.5f);
        CHECK(q->getVertexColors()[1].g == 0.5f && q->getVertexColors()[3].a == 0.5f);
        CHECK(q->getCornerUvsForStyle() == NebulaVisualQuad::ms_cornerUvsForStyle[2]);
        q->setSort(-7.0f);
        CHECK(q->getSort() == -7.0f);
        NebulaVisualQuad *q2 = new NebulaVisualQuad(Vector(0, 0, 0), 1.0f, cols, 0, Vector::zero, false);
        CHECK(!q2->isOriented());
        q2->setSort(3.0f);
        CHECK(*q < *q2);
        delete q2;
        delete q;
        for (int s = 0; s < NebulaVisualQuad::cms_numberOfStyles; ++s)
            for (int i = 0; i < 8; ++i)
                CHECK(NebulaVisualQuad::ms_cornerUvsForStyle[s][i] >= 0.0f && NebulaVisualQuad::ms_cornerUvsForStyle[s][i] <= 1.0f);
        CHECK(std::memcmp(NebulaVisualQuad::ms_cornerUvsForStyle[0], NebulaVisualQuad::ms_cornerUvsForStyle[1], 32) != 0);
        NebulaVisualQuad::remove();
    }

    void testShaderGroup()
    {
        NebulaVisualQuad::install();
        static char shaderStorage[256];
        const Shader &shader = *reinterpret_cast<const Shader *>(shaderStorage);   // never dereferenced by the group
        {
            alignas(NebulaVisualQuadShaderGroup) static char groupStorage[sizeof(NebulaVisualQuadShaderGroup)];   // the destructor would release() the fake shader: never destroyed
            NebulaVisualQuadShaderGroup &group = *new (groupStorage) NebulaVisualQuadShaderGroup(shader, 4, false);
            NebulaVisualQuad *a = new NebulaVisualQuad(Vector(0, 0, 0), 1.0f, cols, 0, Vector::zero, false);
            NebulaVisualQuad *b = new NebulaVisualQuad(Vector(10, 0, 0), 1.0f, cols, 1, Vector::zero, false);
            NebulaVisualQuad *c = new NebulaVisualQuad(Vector(0, 20, 0), 2.0f, cols, 2, Vector::zero, false);
            group.addQuad(a);
            group.addQuad(b);
            group.addQuad(c);
            CHECK_EQ(static_cast<int>(group.getNebulaVisualQuads().size()), 3);

            const Sphere &s = group.getSphere();
            CHECK_NEAR(s.getCenter().x, 4.5f, 1e-4f);   // box of the sphere extents: x -2..11
            CHECK_NEAR(s.getCenter().y, 10.5f, 1e-4f);   // y -1..22

            group.sortQuads(Vector(0, 0, 0));
            CHECK(group.getNebulaVisualQuads()[0] == c);
            CHECK(group.getNebulaVisualQuads()[1] == b);
            CHECK(group.getNebulaVisualQuads()[2] == a);
            CHECK(c->getSort() == -400.0f);
            CHECK(b->getSort() == -100.0f);

            CHECK(group.hasQuadWithinRangeSquared(Vector(10, 1, 0), 2.0f));
            CHECK(!group.hasQuadWithinRangeSquared(Vector(100, 100, 100), 2.0f));
            delete a; delete b; delete c;
        }
        NebulaVisualQuad::remove();
    }

    void testZoneMap()
    {
        ZoneMapObject::setDefaultMembraneCustomizationFields(1, 2);
        CHECK_EQ(ZoneMapObject::getMembraneIndex(0, 0), 1);
        CHECK_EQ(ZoneMapObject::getMembraneIndex(0, 1), 2);
        ZoneMapObject::setAsteroidMembraneCustomizationFields(9, 8);
        CHECK_EQ(ZoneMapObject::getMembraneIndex(10, 0), 9);
        CHECK_EQ(ZoneMapObject::getMembraneIndex(10, 1), 8);
        CHECK_EQ(ZoneMapObject::getMembraneIndex(1, 0), 132);   // static initialiser defaults
        CHECK_EQ(ZoneMapObject::getMembraneIndex(1, 1), 122);

        SpaceVisualsExternals::hooks().getTerrainMapWidthInMeters = [](float &w) { w = 16000.0f; return true; };
        ZoneMapObject zone("space_tatooine");
        CHECK(zone.getSceneId() == "space_tatooine");
        const Vector z = zone.worldLocationToZoneLocation(Vector(8000.0f, -4000.0f, 16000.0f));
        CHECK_NEAR(z.x, 20.0f, 1e-4f);
        CHECK_NEAR(z.y, -10.0f, 1e-4f);
        CHECK_NEAR(z.z, 40.0f, 1e-4f);
        const Vector w = zone.zoneLocationToWorldLocation(z);
        CHECK_NEAR(w.x, 8000.0f, 0.01f);
        CHECK_NEAR(w.z, 16000.0f, 0.01f);
        CHECK_NEAR(zone.worldScaleToZoneScale(400.0f), 1.0f, 1e-5f);
        const Vector ws = zone.worldScaleToZoneScale(Vector(400.0f, 800.0f, 1600.0f));
        CHECK_NEAR(ws.y, 2.0f, 1e-5f);
        CHECK_NEAR(ws.z, 4.0f, 1e-5f);
        CHECK(zone.isPointInZone(Vector(20, -20, 0)));
        CHECK(!zone.isPointInZone(Vector(20.01f, 0, 0)));
        CHECK(!zone.isPointInZone(Vector(0, 0, -20.5f)));
        Transform t;
        t.setPosition_p(Vector(16000.0f, 0, 0));
        CHECK_NEAR(zone.worldTransformToZoneTransform(t).getPosition_p().x, 40.0f, 1e-4f);
        SpaceVisualsExternals::resetHooks();
    }

    void testDust()
    {
        Object ref;
        DustAppearance::LocalShaderPrimitive p(&ref, 200, 50.0f);
        CHECK_EQ(static_cast<int>(p.getPoints().size()), 200);
        CHECK(p.getRadius() == 50.0f);
        bool inside = true;
        for (size_t i = 0; i < p.getPoints().size(); ++i)
            if (p.getPoints()[i].magnitudeSquared() > 50.0f * 50.0f * 1.0001f)
                inside = false;
        CHECK(inside);
        CHECK(p.getDepthSquaredSortKey() == 0.0f);
        CHECK_EQ(p.getVertexBufferSortKey(), 0);
    }

    void testExternals()
    {
        SpaceVisualsExternals::resetHooks();
        CHECK(SpaceVisualsExternals::hooks().getGlobalNebulaDensity() == 1.0f);
        CHECK(SpaceVisualsExternals::hooks().getGlobalNebulaRange() == 16384.0f);
        float w = 5.0f;
        CHECK(!SpaceVisualsExternals::hooks().getTerrainMapWidthInMeters(w));   // default: no terrain, logged UNIMPLEMENTED
        CHECK(!SpaceVisualsExternals::hooks().querySpaceTerrain().hasTerrainObject);
        ZoneMapSpaceStationTable::clear();
        CHECK(ZoneMapSpaceStationTable::getData().empty());
    }
}

int main()
{
    PerThreadData::install();
    MemoryBlockManager::install(false);
    FoundationDebug::setThrowOnFatal(true);
    Object::install(false);
    CustomizationData::install();
    Random::install(12345);
    Transform::install();
    CellProperty::install();
    ObjectExternals::installContainerHooks();
    static AppearanceTemplateList::FileProvider provider = { &nrExists, &nrRead, &nrLogging, &nrTouch };
    AppearanceTemplateList::setFileProvider(&provider);
    AppearanceTemplateList::install(false, false);
    NoRenderAppearanceTemplate::install();
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    std::puts("quad"); testQuad();
    std::puts("group"); testShaderGroup();
    std::puts("zone"); testZoneMap();
    std::puts("dust"); testDust();
    testExternals();
    std::printf("space_visuals_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
