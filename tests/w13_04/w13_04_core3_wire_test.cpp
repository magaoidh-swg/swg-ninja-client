// w13_04_core3_wire_test -- the harvester messages exactly as the Core3 server writes them, run through the client.  No client install is needed; the encoders
// below are written from Core3's packet classes and not from the client's own message classes (HarvesterObjectMessage7.h, InstallationObjectDeltaMessage7.h,
// DeltaMessage.h, HopperList.h, HarvesterResourceDataMessage.h, ResourceHarvesterActivatePageMessage.h, PermissionListCreateMessage.h, EmptyHopperCallback.h):
//   * the installation's synchronized ui (package 7 baseline and delta) updates the operating state, the selected resource pool, the extraction rates, the hopper and the
//     condition, and emits the transceiver messages the harvester window listens to (ClientInstallationSynchronizedUi);
//   * with StructureInstall::installStructures an InstallationObject has its synchronized ui; without the install it does not and says so
//     ("InstallationSynchronizedUi: the installation has no synchronized ui");
//   * the controller message 0xEA (MessageQueueHarvesterResourceData) decodes Core3's list and CuiResourceManager keeps the pool info;
//   * the controller message 0xED the client sends for "empty hopper" (MessageQueueResourceEmptyHopper) is parsed by EmptyHopperCallback::parse;
//   * ResourceHarvesterActivatePageMessage and PermissionListCreateMessage unpack Core3's bytes.
#include "TestHarness.h"

#include "ResourceTestSupport.h"

#include "Archive.h"
#include "ClientCommandQueue.h"
#include "ClientInstallationObjectTemplate.h"
#include "ClientObjectExternals.h"
#include "Command.h"
#include "CommandTable.h"
#include "Crc.h"
#include "CuiResourceManager.h"
#include "Fatal.h"
#include "Game.h"
#include "MemoryBlockManager.h"
#include "MiscServerClientMessages.h"
#include "NetworkScene.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "ResourceTypeManager.h"
#include "StructureInstall.h"
#include "StubGraphicsApi.h"
#include "SurveyConsentMessages.h"
#include "Transceiver.h"
#include "Transform.h"
#include "Universe.h"
#include "ResourceClassObject.h"

#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

using namespace ResTest;

namespace
{
    // ---- the Core3 packet writers (engine3 BaseMessage: little endian, ascii = u16 length + bytes, unicode = u32 length + UTF-16) ------------------------------------------
    struct Core3Packet
    {
        std::vector<uint8_t> b;
        void insertByte(unsigned v) { b.push_back(static_cast<uint8_t>(v)); }
        void insertShort(unsigned v) { insertByte(v & 0xff); insertByte((v >> 8) & 0xff); }
        void insertInt(uint32_t v) { insertShort(v & 0xffff); insertShort(v >> 16); }
        void insertLong(uint64_t v) { insertInt(static_cast<uint32_t>(v & 0xffffffffull)); insertInt(static_cast<uint32_t>(v >> 32)); }
        void insertFloat(float f) { uint32_t v; std::memcpy(&v, &f, 4); insertInt(v); }
        void insertAscii(const std::string &s) { insertShort(static_cast<unsigned>(s.size())); b.insert(b.end(), s.begin(), s.end()); }
        void insertUnicode(const std::u16string &s)
        {
            insertInt(static_cast<uint32_t>(s.size()));
            for (size_t i = 0; i < s.size(); ++i)
                insertShort(s[i]);
        }
    };

    struct SpawnInfo
    {
        uint64_t id;
        std::string name, type;
    };
    struct HopperItem
    {
        uint64_t id;
        float quantity;
    };

    // the package body of HarvesterObjectMessage7 (Core3 writes the operand count 0x05 first; the client ignores it and reads its own variables)
    std::vector<uint8_t> core3Message7(const std::vector<SpawnInfo> &spawns, uint64_t activeSpawn, bool active, float extractionRate, float actualRate, float hopperSize,
                                       int hopperMax, const std::vector<HopperItem> &hopper, unsigned hopperUpdateCounter, unsigned condition)
    {
        Core3Packet p;
        p.insertShort(0x05);                                   // BaseLineMessage(oid, 'HINO', 7, 0x05)
        p.insertByte(1);
        for (int x = 0; x < 2; ++x)                            // insertResourceIDList: the pools, then the same ids as the type ids
        {
            p.insertInt(static_cast<uint32_t>(spawns.size()));
            p.insertInt(static_cast<uint32_t>(spawns.size()));
            for (size_t i = 0; i < spawns.size(); ++i)
                p.insertLong(spawns[i].id);
        }
        p.insertInt(static_cast<uint32_t>(spawns.size()));     // insertResourceNameList
        p.insertInt(static_cast<uint32_t>(spawns.size()));
        for (size_t i = 0; i < spawns.size(); ++i)
            p.insertAscii(spawns[i].name);
        p.insertInt(static_cast<uint32_t>(spawns.size()));     // insertResourceTypeList
        p.insertInt(static_cast<uint32_t>(spawns.size()));
        for (size_t i = 0; i < spawns.size(); ++i)
            p.insertAscii(spawns[i].type);
        p.insertLong(activeSpawn);                             // getActiveResourceSpawnID
        p.insertByte(active ? 1 : 0);                          // isActive
        p.insertInt(static_cast<uint32_t>(static_cast<int>(extractionRate)));   // (int) getExtractionRate  "Extraction Rate Displayed"
        p.insertFloat(extractionRate);                         // "Extract Rate Max"
        p.insertFloat(actualRate);                             // "Current Extract Rate"
        p.insertFloat(hopperSize);                             // getHopperSize
        p.insertInt(static_cast<uint32_t>(hopperMax));         // (int) getHopperSizeMax
        p.insertByte(hopper.empty() ? 0 : static_cast<unsigned>(hopper.size() + 1));   // insertHopperItems
        p.insertInt(static_cast<uint32_t>(hopper.size()));     // HopperList::insertToMessage
        p.insertInt(hopperUpdateCounter);
        for (size_t i = 0; i < hopper.size(); ++i)
        {
            p.insertLong(hopper[i].id);
            p.insertFloat(hopper[i].quantity);
        }
        p.insertByte(condition);                               // "Percentage of Condition"
        return p.b;
    }

    // InstallationObjectDeltaMessage7 / DeltaMessage: the package delta is u16 update count, then (u16 variable index, value) pairs
    struct Core3Delta
    {
        Core3Packet p;
        unsigned count = 0;
        void startUpdate(unsigned type) { ++count; p.insertShort(type); }
        void updateOperating(bool state) { startUpdate(0x06); p.insertByte(state ? 1 : 0); }
        void updateExtractionRate(float rate) { startUpdate(0x09); p.insertFloat(rate); }
        void setNoHopperUpdate() { startUpdate(0x0C); p.insertByte(0); }
        void updateHopper() { startUpdate(0x0C); p.insertByte(1); }
        void updateHopperSize(float size) { startUpdate(0x0A); p.insertFloat(size); }
        void updateActiveResourceSpawn(uint64_t id) { startUpdate(0x05); p.insertLong(id); }
        void startHopperList(unsigned updates, unsigned counter) { startUpdate(0x0D); p.insertInt(updates); p.insertInt(counter); }   // DeltaMessage::startList
        void hopperSet(unsigned idx, uint64_t id, float qty) { p.insertByte(2); p.insertShort(idx); p.insertLong(id); p.insertFloat(qty); }     // HopperList::set
        void hopperAdd(unsigned idx, uint64_t id, float qty) { p.insertByte(1); p.insertShort(idx); p.insertLong(id); p.insertFloat(qty); }     // HopperList::add
        void hopperRemove(unsigned idx) { p.insertByte(0); p.insertShort(idx); }                                                               // DeltaVector::remove
        std::vector<uint8_t> bytes() const
        {
            Core3Packet out;
            out.insertShort(count);
            out.b.insert(out.b.end(), p.b.begin(), p.b.end());
            return out.b;
        }
    };

    // ---- the world --------------------------------------------------------------------------------------------------------------------------------------------------
    struct Seen
    {
        Seen() : active(0), rate(0), rateMax(0), pool(0), poolsModified(0), hopper(0), hopperMax(0), condition(0), ready(0) {}
        int active, rate, rateMax, pool, poolsModified, hopper, hopperMax, condition, ready;
        void onActive(const ClientInstallationSynchronizedUi &) { ++active; }
        void onRate(const ClientInstallationSynchronizedUi &) { ++rate; }
        void onRateMax(const ClientInstallationSynchronizedUi &) { ++rateMax; }
        void onPool(const ClientInstallationSynchronizedUi &) { ++pool; }
        void onPoolsModified(const ClientInstallationSynchronizedUi &) { ++poolsModified; }
        void onHopper(const ClientInstallationSynchronizedUi &) { ++hopper; }
        void onHopperMax(const ClientInstallationSynchronizedUi &) { ++hopperMax; }
        void onCondition(const ClientInstallationSynchronizedUi &) { ++condition; }
        void onReady(const ClientInstallationSynchronizedUi &) { ++ready; }
    };

    typedef ClientInstallationSynchronizedUi::Messages M;

    struct World
    {
        World() : scene("w13_04_wire"), harvester(nullptr), template_(nullptr)
        {
            player.setNetworkId(NetworkId(4242));
            scene.setPlayer(&player);
            Game::setScene(&scene);
        }
        ~World() { Game::setScene(nullptr); }
        InstallationObject *makeHarvester(int64_t id)
        {
            template_ = new ClientInstallationObjectTemplate("object/installation/test/shared_unit.iff");
            harvester = new InstallationObject(template_);
            harvester->setNetworkId(NetworkId(id));
            return harvester;
        }
        ClientInstallationSynchronizedUi *ui() { return harvester ? dynamic_cast<ClientInstallationSynchronizedUi *>(harvester->getClientSynchronizedUi()) : nullptr; }
        void baselines(const std::vector<uint8_t> &bytes)
        {
            Archive::ByteStream package(bytes.data(), bytes.size());
            harvester->applyBaselines(ClientObject::PI_ui, package);
        }
        void deltas(const std::vector<uint8_t> &bytes)
        {
            Archive::ByteStream package(bytes.data(), bytes.size());
            harvester->applyDeltas(ClientObject::PI_ui, package);
        }
        NetworkScene scene;
        Object player;
        InstallationObject *harvester;
        ClientInstallationObjectTemplate *template_;
    };

    const uint64_t kIron = 0x0000000100000001ull;
    const uint64_t kCopper = 0x0000000100000002ull;
    const uint64_t kHarvesterId = 0x0000000200000077ull;

    // ---- 1. the synchronized ui of the installation -------------------------------------------------------------------------------------------------------------------
    void testSyncUiBinding()
    {
        std::printf("-- the installation's synchronized ui exists once StructureInstall::installStructures ran (ClientObjectExternals hook createInstallationSynchronizedUi ->)\n");
        ClientObjectExternals::resetHooks();
        installIdHooks();
        {
            World world;
            InstallationObject *const unbound = world.makeHarvester(5001);
            CHECK(world.ui() == nullptr);                                           // the default hook has none and logs UNIMPLEMENTED
            CHECK(ClientObjectExternals::wasUnimplementedLogged("InstallationSynchronizedUi: the installation has no synchronized ui"));
            delete unbound;
        }
        StructureInstall::installStructures();
        World world;
        InstallationObject *const harvester = world.makeHarvester(5002);
        CHECK(world.ui() != nullptr);
        CHECK(world.ui() && world.ui()->getOwner() == harvester);
        delete harvester;
    }

    // ---- 2. Core3's package 7 baseline and deltas --------------------------------------------------------------------------------------------------------------------
    void testCore3Baseline()
    {
        std::printf("-- HarvesterObjectMessage7 (Core3) -> ClientInstallationSynchronizedUi baselines / callbacks\n");
        World world;
        InstallationObject *const harvester = world.makeHarvester(static_cast<int64_t>(kHarvesterId));
        ClientInstallationSynchronizedUi *const ui = world.ui();
        CHECK(ui != nullptr);
        if (!ui)
            return;
        Seen seen;
        MessageDispatch::Callback callback;
        callback.connect(seen, &Seen::onActive, static_cast<M::Active *>(nullptr));
        callback.connect(seen, &Seen::onRate, static_cast<M::ExtractionRate *>(nullptr));
        callback.connect(seen, &Seen::onRateMax, static_cast<M::ExtractionRateMax *>(nullptr));
        callback.connect(seen, &Seen::onPool, static_cast<M::ResourcePool *>(nullptr));
        callback.connect(seen, &Seen::onPoolsModified, static_cast<M::ResourcePoolsModified *>(nullptr));
        callback.connect(seen, &Seen::onHopper, static_cast<M::Hopper *>(nullptr));
        callback.connect(seen, &Seen::onHopperMax, static_cast<M::HopperMax *>(nullptr));
        callback.connect(seen, &Seen::onCondition, static_cast<M::Condition *>(nullptr));
        callback.connect(seen, &Seen::onReady, static_cast<M::InstallationSynchronizedUiReady *>(nullptr));

        std::vector<SpawnInfo> spawns;
        SpawnInfo a = { kIron, "Bria", "iron_bria" };
        SpawnInfo c = { kCopper, "Cuprite", "copper_borocarbitic" };
        spawns.push_back(a);
        spawns.push_back(c);
        std::vector<HopperItem> hopper;
        HopperItem h = { kIron, 12.5f };
        hopper.push_back(h);
        world.baselines(core3Message7(spawns, kIron, true, 12.5f, 9.25f, 12.5f, 50, hopper, 3, 100));

        CHECK_EQ(ui->getResourcePools().size(), static_cast<size_t>(2));
        CHECK(ui->getResourcePools().size() == 2 && ui->getResourcePools()[0] == NetworkId(static_cast<int64_t>(kIron)) && ui->getResourcePools()[1] == NetworkId(static_cast<int64_t>(kCopper)));
        CHECK_EQ(ui->getResourceTypesId().size(), static_cast<size_t>(2));
        CHECK(ui->getResourceTypesName().size() == 2 && ui->getResourceTypesName()[0] == "Bria" && ui->getResourceTypesName()[1] == "Cuprite");
        CHECK(ui->getResourceTypesParent().size() == 2 && ui->getResourceTypesParent()[1] == "copper_borocarbitic");
        CHECK(ui->getSelectedResourcePool() == NetworkId(static_cast<int64_t>(kIron)));
        CHECK(ui->getActive());
        CHECK_EQ(ui->getExtractionRateMax(), 12);                                   // the displayed (int) rate
        CHECK(ui->getExtractionRateCur() == 12.5f);                                 // Core3's "Extract Rate Max" float
        CHECK(ui->getExtractionRateInstalled() == 9.25f);                           // Core3's "Current Extract Rate" float: the number the window shows as the actual rate
        CHECK(ui->getHopperContentsCur() == 12.5f);
        CHECK_EQ(ui->getHopperContentsMax(), 50);
        CHECK_EQ(ui->getHopperContentsVector().size(), static_cast<size_t>(1));
        CHECK(ui->getHopperContentsVector().size() == 1 && ui->getHopperContentsVector()[0].first == NetworkId(static_cast<int64_t>(kIron)) &&
              ui->getHopperContentsVector()[0].second == 12.5f);
        CHECK_EQ(static_cast<int>(ui->getCondition()), 100);
        CHECK(ui->hasResourcePool(NetworkId(static_cast<int64_t>(kCopper))));
        CHECK(!ui->hasResourcePool(NetworkId(99)));
        CHECK(ui->hasHopperContent(NetworkId(static_cast<int64_t>(kIron))));
        CHECK_EQ(seen.ready, 1);                                                    // applyBaselines -> endBaselines -> InstallationSynchronizedUiReady
        // the change messages of a baseline: every variable that changed from its default
        std::printf("   baseline messages: active %d pool %d poolsModified %d rate %d rateMax %d hopper %d hopperMax %d condition %d\n", seen.active, seen.pool, seen.poolsModified, seen.rate,
                    seen.rateMax, seen.hopper, seen.hopperMax, seen.condition);
        CHECK(seen.active >= 1);
        CHECK(seen.pool >= 1);
        CHECK(seen.rate >= 1);
        CHECK(seen.rateMax >= 1);
        CHECK(seen.hopperMax >= 1);
        // the constructor stores `this` as the source object of nine variables (+0x3c +0x144 +0x15c +0x194 +0x238 +0x178 +0x1b0 +0x1cc +0x1e4) and writes 0 to the source slot of
        // the condition (+0x250): the condition callback never finds an owner, so the condition message is never emitted in the original either (the value is still stored)
        CHECK_EQ(seen.condition, 0);

        // a second baseline (the server re-sends package 7 when the window asks to listen again): Ready again, nothing else changed
        const int activeBefore = seen.active;
        world.baselines(core3Message7(spawns, kIron, true, 12.5f, 9.25f, 12.5f, 50, hopper, 3, 100));
        CHECK_EQ(seen.ready, 2);
        CHECK_EQ(seen.active, activeBefore);

        // InstallationObjectDeltaMessage7: operating off
        Core3Delta d1;
        d1.updateOperating(false);
        world.deltas(d1.bytes());
        CHECK(!ui->getActive());
        CHECK_EQ(seen.active, activeBefore + 1);
        // the same state again: no message
        world.deltas(d1.bytes());
        CHECK_EQ(seen.active, activeBefore + 1);

        // extraction rate (0x09 = the actual rate), hopper size (0x0A), active spawn (0x05)
        Core3Delta d2;
        d2.updateExtractionRate(7.5f);
        d2.updateHopperSize(30.0f);
        d2.updateActiveResourceSpawn(kCopper);
        world.deltas(d2.bytes());
        CHECK(ui->getExtractionRateInstalled() == 7.5f);
        CHECK(ui->getHopperContentsCur() == 30.0f);
        CHECK(ui->getSelectedResourcePool() == NetworkId(static_cast<int64_t>(kCopper)));
        CHECK(ui->getExtractionRateCur() == 12.5f);                                 // untouched

        // updateResourceContainerQuantity: hopper flag, list set, hopper size, rate (one delta, as Core3 builds it)
        Core3Delta d3;
        d3.updateHopper();
        d3.startHopperList(1, 4);
        d3.hopperSet(0, kIron, 20.0f);
        d3.updateHopperSize(32.5f);
        d3.updateExtractionRate(8.0f);
        world.deltas(d3.bytes());
        CHECK_EQ(ui->getHopperContentsVector().size(), static_cast<size_t>(1));
        CHECK(ui->getHopperContentsVector().size() == 1 && ui->getHopperContentsVector()[0].second == 20.0f);
        CHECK(ui->getHopperContentsCur() == 32.5f);
        CHECK(ui->getExtractionRateInstalled() == 8.0f);

        // a new resource enters the hopper (HopperList::add), then one leaves (DeltaVector::remove)
        Core3Delta d4;
        d4.startHopperList(1, 5);
        d4.hopperAdd(1, kCopper, 3.5f);
        world.deltas(d4.bytes());
        CHECK_EQ(ui->getHopperContentsVector().size(), static_cast<size_t>(2));
        CHECK(ui->getHopperContentsVector().size() == 2 && ui->getHopperContentsVector()[1].first == NetworkId(static_cast<int64_t>(kCopper)) &&
              ui->getHopperContentsVector()[1].second == 3.5f);
        Core3Delta d5;
        d5.setNoHopperUpdate();
        d5.startHopperList(1, 6);
        d5.hopperRemove(0);
        world.deltas(d5.bytes());
        CHECK_EQ(ui->getHopperContentsVector().size(), static_cast<size_t>(1));
        CHECK(ui->getHopperContentsVector().size() == 1 && ui->getHopperContentsVector()[0].first == NetworkId(static_cast<int64_t>(kCopper)));
        CHECK(!ui->hasHopperContent(NetworkId(static_cast<int64_t>(kIron))));

        callback.disconnect(seen, &Seen::onActive, static_cast<M::Active *>(nullptr));
        callback.disconnect(seen, &Seen::onRate, static_cast<M::ExtractionRate *>(nullptr));
        callback.disconnect(seen, &Seen::onRateMax, static_cast<M::ExtractionRateMax *>(nullptr));
        callback.disconnect(seen, &Seen::onPool, static_cast<M::ResourcePool *>(nullptr));
        callback.disconnect(seen, &Seen::onPoolsModified, static_cast<M::ResourcePoolsModified *>(nullptr));
        callback.disconnect(seen, &Seen::onHopper, static_cast<M::Hopper *>(nullptr));
        callback.disconnect(seen, &Seen::onHopperMax, static_cast<M::HopperMax *>(nullptr));
        callback.disconnect(seen, &Seen::onCondition, static_cast<M::Condition *>(nullptr));
        callback.disconnect(seen, &Seen::onReady, static_cast<M::InstallationSynchronizedUiReady *>(nullptr));
        delete harvester;
    }

    // ---- 3. the controller messages 0xEA and 0xED --------------------------------------------------------------------------------------------------------------------
    void testControllerMessages()
    {
        std::printf("-- HarvesterResourceDataMessage 0xEA (Core3) -> CuiResourceManager; MessageQueueResourceEmptyHopper 0xED -> EmptyHopperCallback::parse\n");
        // HarvesterResourceDataMessage after the ObjectControllerMessage header: long harvester, int count, per resource long id, ascii name, ascii type, byte density
        Core3Packet p;
        p.insertLong(kHarvesterId);
        p.insertInt(2);
        p.insertLong(kIron);
        p.insertAscii("Bria");
        p.insertAscii("iron_bria");
        p.insertByte(73);
        p.insertLong(kCopper);
        p.insertAscii("Cuprite");
        p.insertAscii("copper_borocarbitic");
        p.insertByte(100);
        Archive::ByteStream stream(p.b.data(), p.b.size());
        Archive::ReadIterator ri = stream.begin();
        HarvesterResourceDataData data;
        data.unpack(ri);
        CHECK(data.harvester == static_cast<int64_t>(kHarvesterId));
        CHECK_EQ(data.resources.size(), static_cast<size_t>(2));
        CHECK(data.resources.size() == 2 && data.resources[0].resourceId == static_cast<int64_t>(kIron) && data.resources[0].name == "Bria" && data.resources[0].resourceClass == "iron_bria" &&
              data.resources[0].flag == 73);
        CHECK(data.resources.size() == 2 && data.resources[1].name == "Cuprite" && data.resources[1].flag == 100);
        CHECK_EQ(ri.getSize(), static_cast<size_t>(0));                              // the layout is consumed exactly

        World world;
        InstallationObject *const harvester = world.makeHarvester(static_cast<int64_t>(kHarvesterId));
        CuiResourceManager::resetForTests();
        CuiResourceManager::install();
        CuiResourceManager::setHarvester(NetworkId(static_cast<int64_t>(kHarvesterId)));
        CuiResourceManager::receiveResourcePoolData(data);
        const CuiResourceManager::ResourceInfo *info = CuiResourceManager::findResourceInfo(NetworkId(static_cast<int64_t>(kIron)));
        CHECK(info != nullptr && info->name == W("Bria") && info->efficiency == 73);
        info = CuiResourceManager::findResourceInfo(NetworkId(static_cast<int64_t>(kCopper)));
        CHECK(info != nullptr && info->name == W("Cuprite") && info->efficiency == 100);
        CuiResourceManager::remove();
        CuiResourceManager::resetForTests();
        delete harvester;

        // the request the client writes: player, harvester, resource, quantity, discard flag, sequence -- EmptyHopperCallback::parse skips tick + player and reads these
        ResourceEmptyHopperData request;
        request.player = 4242;
        request.harvester = static_cast<int64_t>(kHarvesterId);
        request.resource = static_cast<int64_t>(kIron);
        request.quantity = 250;
        request.discard = 1;
        request.sequence = 7;
        Archive::ByteStream packed;
        request.pack(packed);
        CHECK_EQ(packed.getSize(), static_cast<size_t>(8 + 8 + 8 + 4 + 1 + 1));
        Archive::ReadIterator rp = packed.begin();
        int64_t skippedPlayer = 0, harvesterId = 0, resourceId = 0;
        uint32_t quantity = 0;
        uint8_t byte1 = 0, byte2 = 0;
        Archive::get(rp, skippedPlayer);
        Archive::get(rp, harvesterId);          // message->parseLong()
        Archive::get(rp, resourceId);
        Archive::get(rp, quantity);
        Archive::get(rp, byte1);                // Retrieve(0) vs Discard(1)
        Archive::get(rp, byte2);                // checksum? (the sequence the client waits for in GenericResponse)
        CHECK(skippedPlayer == 4242 && harvesterId == static_cast<int64_t>(kHarvesterId) && resourceId == static_cast<int64_t>(kIron));
        CHECK_EQ(quantity, static_cast<uint32_t>(250));
        CHECK_EQ(static_cast<int>(byte1), 1);
        CHECK_EQ(static_cast<int>(byte2), 7);
    }

    // ---- 4. the two UI messages ---------------------------------------------------------------------------------------------------------------------------------------
    void testUiMessages()
    {
        std::printf("-- ResourceHarvesterActivatePageMessage, PermissionListCreateMessage (Core3 bytes)\n");
        Core3Packet page;
        page.insertShort(0x02);
        page.insertInt(0xBD18C679u);                // CRC of "ResourceHarvesterActivatePageMessage::MESSAGE_TYPE"
        page.insertLong(kHarvesterId);
        Archive::ByteStream pageStream(page.b.data(), page.b.size());
        Archive::ReadIterator pageIt = pageStream.begin();
        const ResourceHarvesterActivatePageMessage activate(pageIt);
        CHECK(activate.getHarvesterId() == static_cast<int64_t>(kHarvesterId));
        CHECK(activate.getType() == 0xBD18C679u);
        CHECK(NetworkId(activate.getHarvesterId()).getValueString() == std::to_string(static_cast<int64_t>(kHarvesterId)));

        // PermissionListCreateMessage: the names, an empty second list, the list name
        Core3Packet perm;
        perm.insertShort(0x04);
        perm.insertInt(0x52F364B8u);
        perm.insertInt(2);
        perm.insertUnicode(u"Alice");
        perm.insertUnicode(u"Bob");
        perm.insertInt(0);
        perm.insertUnicode(u"ADMIN");
        Archive::ByteStream permStream(perm.b.data(), perm.b.size());
        Archive::ReadIterator permIt = permStream.begin();
        const PermissionListCreateMessage list(permIt);
        CHECK_EQ(list.getCurrentMembers().size(), static_cast<size_t>(2));
        CHECK(list.getCurrentMembers().size() == 2 && list.getCurrentMembers()[0] == u"Alice" && list.getCurrentMembers()[1] == u"Bob");
        CHECK(list.getNearbyPeople().empty());
        CHECK(list.getListName() == u"ADMIN");
        CHECK(list.getType() == 0x52F364B8u);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    {   // the retail client runs the x87 in 24 bit precision
        unsigned int cw = 0;
        _controlfp_s(&cw, _PC_24, _MCW_PC);
    }
    PerThreadData::install();
    Transform::install();
    MemoryBlockManager::install(false);
    ObjectExternals::resetHooks();
    Object::install(false);
    StubGraphicsApi::install();
    installLocalization();
    ObjectExternals::hooks().alterSchedulerRemoveObject = [](Object *) {};
    ObjectExternals::hooks().getWorldCellProperty = []() -> CellProperty * { return nullptr; };
    struct TestUniverse : public Universe
    {
        virtual void resourceClassTreeLoaded(const std::map<int, ResourceClassObject *> &) {}
        virtual ResourceClassObject *makeResourceClassObject() { return new ResourceClassObject; }
    };
    Universe::installDerived(new TestUniverse);

    testSyncUiBinding();
    testCore3Baseline();
    testControllerMessages();
    testUiMessages();

    std::printf("\n%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
