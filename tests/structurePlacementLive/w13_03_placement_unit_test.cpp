// w13_03_placement_unit_test -- the asset free behaviour of the live structure placement, with expectations that do NOT come from the implementation itself:
//   * the wire form of EnterStructurePlacementModeMessage: the bytes the Core3 server writes (insertShort(3), insertInt(0xE8A54DC1), insertLong(deedid),
//     insertAscii(path)), hand written here, decode to the deed id and the template path, and the client's message packs to the same bytes;
//   * the "placeStructure" command text the server's PlaceStructureCommand tokenizes (deed id, x, z, angle) for every rotation;
//   * the GroundScene camera index of the placement camera is the one the host services use and the ground scene's input routing sends camera 6 to the map at +0x54
//   * the structure footprint seam of the object factory reaches the structure package's function
//   * StructureSeams (the terrain / render world / ribbon seams of the outline objects) replace the UNIMPLEMENTED defaults, and without a terrain the outline code answers "no terrain" without
//     logging a missing seam.
#include "TestHarness.h"

#include "ByteStream.h"
#include "ClientObjectFactory.h"
#include "ClientTangibleObjectTemplate.h"
#include "Crc.h"
#include "GameNetworkMessage.h"
#include "GroundScene.h"
#include "GroundSceneInput.h"
#include "IoWin.h"
#include "Message.h"
#include "MiscServerClientMessages.h"
#include "NetworkId.h"
#include "Object.h"
#include "StructureSeams.h"
#include "StructureVisualExternals.h"
#include "SwgCuiStructureBindings.h"
#include "SwgCuiStructureHost.h"
#include "SwgCuiStructurePlacement.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    void putLe(std::vector<uint8_t> &v, uint64_t value, int bytes)
    {
        for (int i = 0; i < bytes; ++i)
            v.push_back(static_cast<uint8_t>(value >> (8 * i)));
    }

    // what Core3 sends: short 3 (the member count), int 0xE8A54DC1, long deed id, ascii template path (u16 length + bytes)
    std::vector<uint8_t> core3Bytes(uint64_t deedId, const std::string &path)
    {
        std::vector<uint8_t> v;
        putLe(v, 3, 2);
        putLe(v, 0xE8A54DC1u, 4);
        putLe(v, deedId, 8);
        putLe(v, path.size(), 2);
        v.insert(v.end(), path.begin(), path.end());
        return v;
    }

    void testWire()
    {
        std::printf("-- EnterStructurePlacementModeMessage: the bytes of the Core3 server\n");
        CHECK_EQ(MessageDispatch::MessageBase::makeMessageTypeFromString("EnterStructurePlacementModeMessage"), 0xE8A54DC1ul);   // the opcode the server writes

        const std::string path = "object/building/player/shared_player_house_corellia_small_style_01.iff";
        const uint64_t deed = 4294967303ull;
        const std::vector<uint8_t> wire = core3Bytes(deed, path);

        Archive::ByteStream stream;
        stream.put(wire.data(), wire.size());
        Archive::ReadIterator ri = stream.begin();
        const EnterStructurePlacementModeMessage received(ri);
        CHECK_EQ(received.getDeedNetworkId(), static_cast<int64_t>(deed));
        CHECK_EQ(received.getStructureSharedObjectTemplateName(), path);

        const EnterStructurePlacementModeMessage built(static_cast<int64_t>(deed), path);
        const Archive::ByteStream packed = built.pack();
        CHECK_EQ(packed.getSize(), wire.size());
        CHECK(packed.getSize() == wire.size() && std::memcmp(packed.getBuffer(), wire.data(), wire.size()) == 0);
    }

    // PlaceStructureCommand (Core3) reads: long deed id, float x, float y(z), int angle; angle * 90 degrees, a value above 3 is refused
    void testCommandText()
    {
        std::printf("-- the placeStructure command the server tokenizes\n");
        const char *const expected[4] = { "8589934599 -1245.50 3377.25 0", "8589934599 -1245.50 3377.25 1", "8589934599 -1245.50 3377.25 2", "8589934599 -1245.50 3377.25 3" };
        for (int rotation = 0; rotation < 4; ++rotation)
            CHECK_EQ(SwgCuiStructurePlacement::makePlaceStructureParameters(NetworkId(8589934599LL), Vector(-1245.5f, 21.0f, 3377.25f), static_cast<RotationType>(rotation)), std::string(expected[rotation]));
        CHECK_EQ(Crc::normalizeAndCalculate("placeStructure"), Crc::normalizeAndCalculate("PLACESTRUCTURE"));       // the command names are crc'd case insensitively
    }

    class RecordingTarget : public GroundSceneInput::InputTarget
    {
    public:
        RecordingTarget() : events(0), repeats(0), messages(0) {}
        virtual void appendMessage(int, float, uint32_t) { ++messages; }
        virtual uint32_t getShiftState() const { return 0; }
        virtual void processEvent(const IoEvent &) { ++events; }
        virtual void handleRepeats(float) { ++repeats; }
        int events, repeats, messages;
    };

    void testGroundSceneCameraSix()
    {
        std::printf("-- GroundScene: camera 6 is the placement camera, its input map is the one at +0x54\n");
        CHECK_EQ(static_cast<int>(GroundScene::CI_6), SwgCuiStructureHost::c_placementCameraIndex);
        CHECK_EQ(GroundScene::NUMBER_OF_CAMERAS, 7);

        RecordingTarget ground, map50, map54, map58;
        GroundSceneInput::InputRoutes routes = { &ground, &map50, &map54, &map58 };
        IoEvent update;
        std::memset(static_cast<void *>(&update), 0, sizeof(update));
        update.type = IOET_Update;
        update.arg3 = 0.05f;
        GroundSceneInput::routeInputEvent(update, GroundScene::CI_6, routes, nullptr);
        CHECK(map54.events == 1 && map54.repeats == 1);
        CHECK(ground.events == 0 && map50.events == 0 && map58.events == 0);
        // the mouse wheel keeps its zoom message in this mode only (cameras 3 and 5 clear it)
        IoEvent wheel;
        std::memset(static_cast<void *>(&wheel), 0, sizeof(wheel));
        wheel.type = IOET_MouseMove;
        wheel.arg2 = IOMT_TranslateZ;
        wheel.arg3 = 1.0f;
        GroundSceneInput::routeInputEvent(wheel, GroundScene::CI_6, routes, nullptr);
        CHECK_EQ(map54.messages, 1);
        GroundSceneInput::routeInputEvent(wheel, GroundScene::CI_free, routes, nullptr);
        CHECK_EQ(map54.messages, 1);
    }

    // ---- the footprint seam of the object factory -------------------------------------------------------------------------------------------------------------
    int g_footprintCalls = 0;
    const Object *g_footprintObject = nullptr;
    void recordFootprint(Object &object, const SharedObjectTemplate &)
    {
        ++g_footprintCalls;
        g_footprintObject = &object;
    }

    void testFactorySeam()
    {
        std::printf("-- ClientObjectFactory::applyStructureFootprint reaches the structure package's function\n");
        ClientTangibleObjectTemplate *const objectTemplate = new ClientTangibleObjectTemplate("object/tangible/test/shared_unit.iff");
        Object *const object = new Object();
        ClientObjectFactory::setStructureFootprintFunction(&recordFootprint);
        ClientObjectFactory::applyStructureFootprint(*object, *objectTemplate);
        CHECK_EQ(g_footprintCalls, 1);
        CHECK(g_footprintObject == object);
        ClientObjectFactory::setStructureFootprintFunction(nullptr);
        ClientObjectFactory::applyStructureFootprint(*object, *objectTemplate);       // the default: no footprint file name, nothing happens
        CHECK_EQ(g_footprintCalls, 1);
        delete object;
        delete objectTemplate;
    }

    void testSeams()
    {
        std::printf("-- StructureSeams / SwgCuiStructureBindings\n");
        StructureVisualExternals::resetHooks();
        const StructureVisualExternals::Hooks before = StructureVisualExternals::hooks();
        StructureSeams::bind();
        const StructureVisualExternals::Hooks &after = StructureVisualExternals::hooks();
        CHECK(after.terrainIsAvailable != before.terrainIsAvailable);
        CHECK(after.terrainGetChunkWidth != before.terrainGetChunkWidth);
        CHECK(after.terrainGetHeight != before.terrainGetHeight);
        CHECK(after.renderWorldAddObjectNotifications != before.renderWorldAddObjectNotifications);
        CHECK(after.createRibbonAppearance != before.createRibbonAppearance);
        CHECK(after.getRibbonPoints != before.getRibbonPoints);
        CHECK(after.setRibbonPoints != before.setRibbonPoints);

        // no terrain object exists: the answers are "no terrain" (the structure code then builds no outline)
        CHECK(!after.terrainIsAvailable());
        CHECK_EQ(after.terrainGetChunkWidth(), 0.0f);
        float height = 12.5f;
        CHECK(!after.terrainGetHeight(Vector(1.0f, 0.0f, 2.0f), height));
        CHECK_EQ(height, 12.5f);                                    // untouched
        StructureSeams::bind();                                      // idempotent
        CHECK(StructureVisualExternals::hooks().terrainIsAvailable == after.terrainIsAvailable);
        StructureVisualExternals::resetHooks();

        // the host services the ground scene answers: without a scene there is no camera index and no placement camera
        SwgCuiStructureHost::reset();
        SwgCuiStructureBindings::install();
        int index = 5;
        CHECK(!SwgCuiStructureHost::getCurrentCameraIndex(index));
        CHECK(SwgCuiStructureHost::getPlacementCamera() == nullptr);
        CHECK(SwgCuiStructureHost::getGameWorkspace() == nullptr);   // no HUD workspace yet (CuiWorkspace::getGameWorkspace)
        CHECK(SwgCuiStructureHost::services().isSinglePlayer != nullptr && !SwgCuiStructureHost::isSinglePlayer());
        SwgCuiStructureHost::reset();
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    testWire();
    testCommandText();
    testGroundSceneCameraSix();
    testFactorySeam();
    testSeams();
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
