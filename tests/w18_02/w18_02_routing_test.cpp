// w18_02_routing_test -- three messages of the container / dialog flow, built byte for byte the way the Core3 server builds them
// (MMOCoreORB/src/server/zone/packets/scene/ClientOpenContainerMessage.h, SceneObjectDestroyMessage.h, ui/SuiCreatePageMessage.h with
// player/sui/SuiPageData.cpp + SuiCommand.h), must reach the client's receivers:
//   ClientOpenContainerMessage  the answer to the "openContainer" command: the scene receiver opens the container's window (CuiInventoryManager::handleItemOpen)
//   SceneDestroyObject  the object stream store (GroundScene) through the MessageDispatch router
//   SuiCreatePageMessage  CuiDataDrivenPageManager's listener and the wire layout of SuiPageData: page id, page name, the commands with their wide and
//                               narrow parameters, the associated object, the range, one unread id
// For each type the routing audit (GameMessageAudit) must call the message consumed once the receivers exist.
#include "TestHarness.h"
#include "W1802World.h"

#include "CuiDataDrivenPageManager.h"
#include "CellProperty.h"
#include "ConfigSharedObject.h"
#include "Emitter.h"
#include "Fatal.h"
#include "GameMessageAudit.h"
#include "GameMessageEnvelope.h"
#include "GameMessageRouter.h"
#include "GameMessages.h"
#include "GroundSceneMessages.h"
#include "GroundSceneReceiver.h"
#include "MemoryBlockManager.h"
#include "MiscServerClientMessages.h"
#include "SuiPageData.h"
#include "NetworkIdManager.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "Random.h"
#include "SuiMessages.h"
#include "Transform.h"

#include <cstdio>
#include <exception>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

using namespace W1802;

namespace
{
    // the object stream store behind the router (GameNetworkBindings makes the same adapter for the executable)
    class StoreSink : public WorldSink
    {
    public:
        virtual void handleMessage(const uint8_t *data, size_t size) { store.handleMessage(data, size); }
        virtual std::vector<std::string> handledNames() const { return store.handledNames(); }
        virtual std::vector<std::string> parseOnlyNames() const { return store.parseOnlyNames(); }
        GroundSceneMessages store;
    };
    StoreSink *g_store = nullptr;
    WorldSink *makeStoreSink()
    {
        g_store = new StoreSink;
        return g_store;
    }

    struct OpenCall
    {
        int64_t id;
        std::string slot;
    };
    std::vector<OpenCall> g_opened;

    // the whole message as the client's dispatcher receives it: u16 operand count, u32 type, members (the transport header of the engine is not part of it)
    void emit(MessageDispatch::Emitter &emitter, unsigned long type, const Core3Writer &w)
    {
        const GameMessageEnvelope envelope(type, w.stream());
        emitter.emitMessage(envelope);
    }

    unsigned long typeOf(const char *name) { return GameNetworkMessage::calculateType(name); }

    // =========================================================================================================================================================== 1
    void testClientOpenContainer(MessageDispatch::Emitter &emitter)
    {
        std::printf("-- ClientOpenContainerMessage (Core3: u16 4, crc 0xDCA57409, the container id, int 0, short 0) -> the scene receiver -> the container window\n");
        CHECK_EQ(typeOf("ClientOpenContainerMessage"), 0xDCA57409ul);                           // Core3's constant
        ClientObject *const chest = makeHolder();
        const int64_t chestId = chest->getNetworkId().getValue();
        g_opened.clear();
        {
            Core3Writer w;
            w.insertShort(0x04);
            w.insertInt(0xDCA57409u);
            w.insertLong(static_cast<uint64_t>(chestId));
            w.insertInt(0);
            w.insertShort(0);
            emit(emitter, 0xDCA57409ul, w);
            CHECK_EQ(g_opened.size(), static_cast<size_t>(1));
            if (g_opened.size() == 1)
                CHECK(g_opened[0].id == chestId && g_opened[0].slot.empty());                  // the slot name is the u16 length 0 of the int; the rest is trailing
        }
        {
            // the variant for a closing factory / container (ClientOpenContainerMessage(container, true)): the short is 2 -- the same message for the client
            Core3Writer w;
            w.insertShort(0x04);
            w.insertInt(0xDCA57409u);
            w.insertLong(static_cast<uint64_t>(chestId));
            w.insertInt(0);
            w.insertShort(2);
            emit(emitter, 0xDCA57409ul, w);
            CHECK_EQ(g_opened.size(), static_cast<size_t>(2));
        }
        {
            // an object the client does not have: nothing opens
            Core3Writer w;
            w.insertShort(0x04);
            w.insertInt(0xDCA57409u);
            w.insertLong(0x7e570002ull);
            w.insertInt(0);
            w.insertShort(0);
            emit(emitter, 0xDCA57409ul, w);
            CHECK_EQ(g_opened.size(), static_cast<size_t>(2));
        }
        // the message with the slot name of the client's own layout (u16 length, chars) after the id
        {
            Core3Writer w;
            w.insertShort(0x03);
            w.insertInt(0xDCA57409u);
            w.insertLong(static_cast<uint64_t>(chestId));
            w.insertAscii("hold_r");
            emit(emitter, 0xDCA57409ul, w);
            CHECK(g_opened.size() == 3 && g_opened[2].slot == "hold_r");
        }
        delete chest;
    }

    // =========================================================================================================================================================== 2
    void testSceneDestroy(MessageDispatch::Emitter &emitter)
    {
        std::printf("-- SceneDestroyObject (Core3: u16 3, crc 0x4D45D504, the object id, the hyperspace byte) -> the router -> the object stream store\n");
        CHECK_EQ(typeOf("SceneDestroyObject"), 0x4D45D504ul);
        CHECK(g_store != nullptr);
        if (!g_store)
            return;
        const WorldMessageStats before = g_store->store.stats().count("SceneDestroyObject") ? g_store->store.stats().find("SceneDestroyObject")->second : WorldMessageStats();
        const uint64_t objectsBefore = g_store->store.objectCount();
        {
            Core3Writer w;
            w.insertShort(0x03);
            w.insertInt(0x4D45D504u);
            w.insertLong(0x0000000500000099ull);
            w.insertByte(0);
            emit(emitter, 0x4D45D504ul, w);
        }
        {
            Core3Writer w;
            w.insertShort(0x03);
            w.insertInt(0x4D45D504u);
            w.insertLong(0x0000000500000098ull);
            w.insertByte(1);                                                                   // hyperspace
            emit(emitter, 0x4D45D504ul, w);
        }
        const std::map<std::string, WorldMessageStats>::const_iterator it = g_store->store.stats().find("SceneDestroyObject");
        CHECK(it != g_store->store.stats().end());
        if (it != g_store->store.stats().end())
        {
            CHECK_EQ(it->second.handled - before.handled, static_cast<uint64_t>(2));
            CHECK_EQ(it->second.parseErrors - before.parseErrors, static_cast<uint64_t>(0));
            CHECK_EQ(it->second.leftoverBytes - before.leftoverBytes, static_cast<uint64_t>(0));    // the layout is consumed to the last byte
            CHECK_EQ(it->second.leftoverMessages - before.leftoverMessages, static_cast<uint64_t>(0));
        }
        CHECK(g_store->store.objectCount() == objectsBefore);                                    // an unknown id: nothing to remove, nothing created
        // the client's own class reads the same bytes
        {
            Core3Writer w;
            w.insertShort(0x03);
            w.insertInt(0x4D45D504u);
            w.insertLong(0x0000000500000099ull);
            w.insertByte(1);
            const Archive::ByteStream bytes = w.stream();
            Archive::ReadIterator ri = bytes.begin();
            const SceneDestroyObject m(ri);
            CHECK(m.getObjectId() == 0x0000000500000099ll && m.getHyperspace());
        }
    }

    // =========================================================================================================================================================== 3
    // SuiPageData::toBinaryStream: writeInt(id), rootPage (u16 length + chars), writeInt(commands), each SuiCommand::toBinaryStream (writeByte(type), writeInt(wide count) +
    // UnicodeString::toBinaryStream (u32 length + utf-16 chars) each, writeInt(narrow count) + String::toBinaryStream each), writeLong(target), writeFloat(range), writeLong(unknown)
    Core3Writer core3SuiPage(const char *crcName, uint32_t crc, int pageId, const std::string &rootPage)
    {
        (void)crcName;
        Core3Writer w;
        w.insertShort(0x02);
        w.insertInt(crc);
        w.insertInt(static_cast<uint32_t>(pageId));
        w.insertAscii(rootPage);
        return w;
    }
    void core3SuiCommand(Core3Writer &w, uint8_t type, const std::vector<std::string> &wide, const std::vector<std::string> &narrow)
    {
        w.insertByte(type);
        w.insertInt(static_cast<uint32_t>(wide.size()));
        for (size_t i = 0; i < wide.size(); ++i)
            w.insertUnicode(wide[i]);
        w.insertInt(static_cast<uint32_t>(narrow.size()));
        for (size_t i = 0; i < narrow.size(); ++i)
            w.insertAscii(narrow[i]);
    }

    void testSuiCreatePage(MessageDispatch::Emitter &emitter)
    {
        std::printf("-- SuiCreatePageMessage (Core3 SuiPageData::toBinaryStream) -> the client's SuiWire layout and CuiDataDrivenPageManager's listener\n");
        CHECK_EQ(typeOf("SuiCreatePageMessage"), 0xD44B7259ul);
        CHECK_EQ(typeOf("SuiUpdatePageMessage"), static_cast<unsigned long>(GameNetworkMessage::calculateType("SuiUpdatePageMessage")));
        Core3Writer w = core3SuiPage("SuiCreatePageMessage", 0xD44B7259u, 77, "Script.messageBox");
        w.insertInt(3);                                                                         // the command count
        core3SuiCommand(w, 1, std::vector<std::string>(), std::vector<std::string>{ "Prompt", "Prompt.lblPrompt" });                          // SCT_clearDataSource-like: narrow only
        core3SuiCommand(w, 2, std::vector<std::string>{ "Do you really want to?" }, std::vector<std::string>{ "Prompt.lblPrompt", "Text" });  // a wide and two narrow parameters
        core3SuiCommand(w, 7, std::vector<std::string>{ "a", "b" }, std::vector<std::string>());
        w.insertLong(0x0000000500000123ull);                                                    // targetNetworkId
        w.insertFloat(32.5f);                                                                   // forceCloseDistance
        w.insertLong(0);                                                                        // unknownNetworkId

        {
            const Archive::ByteStream bytes = w.stream();
            Archive::ReadIterator ri = bytes.begin();
            const SuiCreatePageMessage create(ri);
            const SuiWire::PageData &page = create.getPageData();
            CHECK(page.pageId == 77 && page.pageName == "Script.messageBox");
            CHECK_EQ(page.commands.size(), static_cast<size_t>(3));
            if (page.commands.size() == 3)
            {
                CHECK(page.commands[0].type == 1 && page.commands[0].wide.empty() && page.commands[0].narrow.size() == 2);
                CHECK(page.commands[0].narrow[0] == "Prompt" && page.commands[0].narrow[1] == "Prompt.lblPrompt");
                CHECK(page.commands[1].type == 2 && page.commands[1].wide.size() == 1 && text(page.commands[1].wide[0]) == "Do you really want to?");
                CHECK(page.commands[1].narrow.size() == 2 && page.commands[1].narrow[1] == "Text");
                CHECK(page.commands[2].type == 7 && page.commands[2].wide.size() == 2 && page.commands[2].narrow.empty());
            }
            CHECK(page.associatedObjectId == 0x0000000500000123ll && page.maxRangeFromObject == 32.5f);
            // the full class the manager creates the page from
            const SuiPageData full = CuiDataDrivenPageManager::toPageData(page);
            CHECK(full.getPageId() == 77 && full.getPageName() == "Script.messageBox");
            CHECK(full.getAssociatedObjectId().getValue() == 0x0000000500000123ll && full.getMaxRangeFromObject() == 32.5f);
            CHECK_EQ(full.getCommands().size(), static_cast<size_t>(3));
            if (full.getCommands().size() == 3)
            {
                CHECK(static_cast<int>(full.getCommands()[1].getType()) == 2);
                CHECK(full.getCommands()[1].getParametersWide().size() == 1 && text(full.getCommands()[1].getParametersWide()[0]) == "Do you really want to?");
                CHECK(full.getCommands()[1].getParametersNarrow().size() == 2 && full.getCommands()[1].getParametersNarrow()[0] == "Prompt.lblPrompt");
            }
        }
        // the consumer: the manager's listener is connected to the name; the audit calls it consumed
        const GameMessageAudit::Verdict verdict = GameMessageAudit::classify(emitter, 0xD44B7259ul);
        CHECK(verdict.disposition == GameMessageAudit::DispositionConsumed);
        CHECK(verdict.managerReceivers >= 1);
        CHECK(std::string(verdict.name) == "SuiCreatePageMessage");
    }

    // =========================================================================================================================================================== 4
    void testAudit(MessageDispatch::Emitter &emitter)
    {
        std::printf("-- the routing audit calls the three types consumed (and the original connects receivers for them)\n");
        const char *const names[] = { "ClientOpenContainerMessage", "SceneDestroyObject", "SuiCreatePageMessage", "SuiUpdatePageMessage", "SuiForceClosePage" };
        for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
        {
            const GameMessageAudit::Verdict v = GameMessageAudit::classify(emitter, typeOf(names[i]));
            std::printf("  %-28s 0x%08lx  consumed=%d manager receivers=%u router role=%d original receiver 0x%x\n", names[i], static_cast<unsigned long>(v.type),
                        v.disposition == GameMessageAudit::DispositionConsumed ? 1 : 0, v.managerReceivers, static_cast<int>(v.routerRole), v.originalAddress);
            CHECK(v.disposition == GameMessageAudit::DispositionConsumed);
            CHECK(v.originalAddress != 0);
        }
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    FoundationDebug::setReportSink([](int, const char *) {});
    PerThreadData::install();
    Random::install(1);
    ConfigSharedObject::installDefaults();
    Transform::install();
    CellProperty::install();
    ObjectExternals::installContainerHooks();
    MemoryBlockManager::install(false);
    installLocalization();
    bindObjectHooks();

    // the receivers the executable installs: the router over the object stream store, the scene receiver, the SUI manager
    GameMessageRouter::install(&makeStoreSink);
    GroundSceneReceiver::services().openContainer = [](ClientObject &object, const std::string &slotName) {
        // the executable's binding (CuiRuntime.cpp): CuiInventoryManager::handleItemOpen(object, slotName, 0, 0, true, 1) -- here the call is recorded
        OpenCall c = { object.getNetworkId().getValue(), slotName };
        g_opened.push_back(c);
    };
    GroundSceneReceiver sceneReceiver([](int) {});
    CuiDataDrivenPageManager::install();
    MessageDispatch::Emitter emitter;

    const auto guarded = [](const char *name, const std::function<void()> &section) {
        try
        {
            section();
        }
        catch (const std::exception &e)
        {
            ++TestHarness::checks();
            ++TestHarness::failures();
            std::printf("FAIL %s: exception: %s\n", name, e.what());
        }
    };
    guarded("open container", [&]() { testClientOpenContainer(emitter); });
    guarded("scene destroy", [&]() { testSceneDestroy(emitter); });
    guarded("sui create page", [&]() { testSuiCreatePage(emitter); });
    guarded("audit", [&]() { testAudit(emitter); });

    CuiDataDrivenPageManager::remove();
    GameMessageRouter::remove();
    GroundSceneReceiver::services().openContainer = nullptr;
    std::printf("\nw18_02_routing_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
