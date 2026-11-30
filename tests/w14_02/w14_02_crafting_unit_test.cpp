// w14_02_crafting_unit_test -- crafting stations, tools and results: behaviour with expectations derived by hand.
//   * TangibleObject::startCrafting / stopCrafting and getCraftingManfSchematic: the game object type tests (a template without the tool /
//     station type is left alone: no command, no synchronized ui), the command names and the wire format of CraftingToolSyncUi's baseline (u16 operand count + two ids)
//   * CuiCraftManagerHost::toolStartCrafting / toolStopCrafting default to those
//   * CraftResultManagerHost: the random draw is the global generator's, the datapad of a player that does not exist is null
//   * ResourceIconBinding: the engine IconAssetProvider (watcher semantics of the cached icon objects, the "not a sprite" outcome)
// No client install needed.
#include "TestHarness.h"

#include "Appearance.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientTangibleObjectTemplate.h"
#include "CraftResultManagerHost.h"
#include "Crc.h"
#include "CuiCraftManagerHost.h"
#include "Fatal.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "ObjectTemplateList.h"
#include "PerThreadData.h"
#include "Random.h"
#include "ResourceIconBinding.h"
#include "ResourceIconManager.h"
#include "TangibleObject.h"
#include "UnicodeUtils.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    struct Sent
    {
        uint32_t crc;
        int64_t target;
        std::string params;
    };
    std::vector<Sent> g_sent;

    void recordCommand(uint32_t crc, const NetworkId &target, const Unicode::String &params)
    {
        Sent s;
        s.crc = crc;
        s.target = target.getValue();
        s.params = Unicode::wideToNarrow(params);
        g_sent.push_back(s);
    }

    void reportSink(int, const char *) {}

    TangibleObject *makeObject(int64_t id)
    {
        ClientTangibleObjectTemplate *t = new ClientTangibleObjectTemplate("object/tangible/test/shared_unit.iff");
        TangibleObject *o = new TangibleObject(t);
        o->setNetworkId(NetworkId(id));
        return o;
    }

    void testTypeTests()
    {
        std::printf("-- startCrafting / stopCrafting leave other game object types alone\n");
        ClientObjectExternals::hooks().enqueueCommand = &recordCommand;
        g_sent.clear();
        TangibleObject *const o = makeObject(7001);
        CHECK(o->getGameObjectType() != 0x8001);
        o->startCrafting();                                  // type != 0x8001 -> nothing
        CHECK(g_sent.empty());
        CHECK(o->getClientSynchronizedUi() == nullptr);
        o->stopCrafting();                                   // same test
        CHECK(g_sent.empty());
        CHECK(o->getCraftingManfSchematicObject() == nullptr);   // type != 0x2006
        CHECK(o->getCraftingPrototypeId().getValue() == 0);
        delete o;
    }

    void testHostDefaults()
    {
        std::printf("-- CuiCraftManagerHost::toolStartCrafting / toolStopCrafting are the object's\n");
        g_sent.clear();
        TangibleObject *const o = makeObject(7002);
        CuiCraftManagerHost &host = CuiCraftManagerHost::get();
        host.toolStartCrafting(*o);
        host.toolStopCrafting(*o);
        CHECK(g_sent.empty());                               // a plain tangible: both are no-ops, and neither logs UNIMPLEMENTED any more
        delete o;
    }

    void testSyncUiBaseline()
    {
        std::printf("-- CraftingToolSyncUi: two CachedNetworkIds in the package, in the order of the constructor\n");
        TangibleObject *const o = makeObject(7003);
        ClientSynchronizedUi *const sync = TangibleObject::installCraftingToolSyncUiForTesting(*o);      // ClientObject::setSynchronizedUi
        CHECK(o->getClientSynchronizedUi() == sync);
        CHECK(o->getCraftingPrototypeId().getValue() == 0);

        Archive::ByteStream baseline;
        Archive::put(baseline, static_cast<uint16_t>(2));    // the AutoByteStream operand count
        Archive::put(baseline, NetworkId(111222333LL));      // +0x28 the prototype
        Archive::put(baseline, NetworkId(444555666LL));      // +0x58 the manufacture schematic
        Archive::ReadIterator source = baseline.begin();
        sync->applyBaselines(source);
        CHECK_EQ(source.getSize(), static_cast<size_t>(0));
        CHECK(o->getCraftingPrototypeId().getValue() == 111222333LL);
        CHECK(o->getCraftingManfSchematicObject() == nullptr);   // not a station (type 0x2006): the answer is null whatever the ui holds
        delete o;                                            // ~ClientObject deletes the ui
    }

    void testResultHost()
    {
        std::printf("-- CraftResultManagerHost: random draw and datapad\n");
        Random::setSeed(12345);
        const int a = static_cast<int>(Random::random());
        const int b = static_cast<int>(Random::random());
        Random::setSeed(12345);
        CraftResultManagerHost::Host host;
        CHECK_EQ(host.randomDraw(), a);                      // RandomGenerator::random on the global generator
        CHECK_EQ(host.randomDraw(), b);
        CHECK(a != b);
        CHECK(host.getPlayerDatapad() == nullptr);           // no player creature in the default CuiManagersHost
    }

    void testIconProvider()
    {
        std::printf("-- ResourceIconBinding provider\n");
        IconAssetProvider &p = ResourceIconBinding::provider();
        void *const object = p.createObjectWithAppearance(nullptr);
        CHECK(object != nullptr);
        CHECK(p.isObjectAlive(object));
        delete static_cast<Object *>(object);                // an outside delete clears the Watcher<Object> of the map entry (relies on this)
        CHECK(!p.isObjectAlive(object));
        p.destroyObject(object);                             // must not delete it a second time

        void *const second = p.createObjectWithAppearance(nullptr);
        p.destroyObject(second);
        CHECK(!p.isObjectAlive(second));

        Appearance *const bare = new Appearance(nullptr);
        const void *texture = nullptr;
        CHECK_EQ(static_cast<int>(p.getMainTexture(bare, texture)), static_cast<int>(IconAssetProvider::TS_notSprite));    // the sprite cast fails
        CHECK(texture == nullptr);
        p.destroyAppearance(bare);

        CHECK(!p.treeFileExists("appearance/ui_res_inorganic.spr"));   // no file provider installed: nothing exists
        CHECK(!ResourceIconBinding::isInstalled());
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setReportSink(&reportSink);
    PerThreadData::install();
    ObjectTemplateList::install(false);
    PerThreadData::threadInstall();
    Random::install(1);
    ObjectExternals::hooks().networkIdManagerAddObject = [](Object *o) { NetworkIdManager::addObject(*o); };
    ObjectExternals::hooks().networkIdManagerRemoveObject = [](Object *o) { NetworkIdManager::removeObject(*o); };
    testTypeTests();
    testHostDefaults();
    testSyncUiBaseline();
    testResultHost();
    testIconProvider();
    std::printf("w14_02_crafting_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
