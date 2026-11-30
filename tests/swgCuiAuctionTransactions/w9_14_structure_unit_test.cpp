// w9_14_structure_unit_test -- behaviour of the structure placement code with expectations derived by hand from the behaviour of the original client:
//   * the footprint cell -> lot mapping of StructurePlacementCamera::drawScene (the four cases of the switch) against LotManager::canPlace: for a footprint with
//     ONE hard cell, canPlace is false exactly when the lot the drawing maps that cell to is blocked, for all four rotations and every cell;
//   * SwgCuiStructurePlacement: the rotation keys, the placeStructure command text and hash, setData failures, the activation (camera 6, the HUD) and deactivation;
//   * the SwgCuiStructureHost wrappers.
// The camera itself (alter / drawScene) needs the renderer and the terrain and is covered by the cell mapping test only.
#include "TestHarness.h"
#include "Fatal.h"
#include "AuctionTestSupport.h"

#include "AxialBox.h"
#include "BoxExtent.h"
#include "Crc.h"
#include "CuiManagersHost.h"
#include "CuiMediatorFactory.h"
#include "Iff.h"
#include "LotManager.h"
#include "Object.h"
#include "StructureFootprint.h"
#include "StructurePlacementCamera.h"
#include "SwgCuiStructureHost.h"
#include "SwgCuiStructurePlacement.h"
#include "UIButton.h"
#include "UIMessage.h"
#include "UIPage.h"

#include <cmath>
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <tuple>
#include <vector>

using namespace AuctionTest;

namespace
{
    // FORM FOOT { FORM 0000 { INFO, PRNT } } (the layout of tests/structure/lot_unit.inc)
    uint32_t floatBitsOf(float f) { uint32_t v; std::memcpy(&v, &f, 4); return v; }
    std::vector<uint8_t> makeFootprintFile(int w, int h, int px, int pz, float hardTol, float structTol, const std::vector<std::string> &rows)
    {
        std::vector<uint8_t> info, prnt;
        auto le32 = [](std::vector<uint8_t> &v, uint32_t x) { for (int i = 0; i < 4; ++i) v.push_back(static_cast<uint8_t>(x >> (8 * i))); };
        auto be32 = [](std::vector<uint8_t> &v, uint32_t x) { for (int i = 3; i >= 0; --i) v.push_back(static_cast<uint8_t>(x >> (8 * i))); };
        le32(info, static_cast<uint32_t>(w)); le32(info, static_cast<uint32_t>(h)); le32(info, static_cast<uint32_t>(px)); le32(info, static_cast<uint32_t>(pz));
        le32(info, floatBitsOf(hardTol)); le32(info, floatBitsOf(structTol));
        for (size_t i = 0; i < rows.size(); ++i) { prnt.insert(prnt.end(), rows[i].begin(), rows[i].end()); prnt.push_back(0); }
        std::vector<uint8_t> inner, foot, file;
        inner.insert(inner.end(), { '0', '0', '0', '0', 'I', 'N', 'F', 'O' }); be32(inner, static_cast<uint32_t>(info.size())); inner.insert(inner.end(), info.begin(), info.end());
        inner.insert(inner.end(), { 'P', 'R', 'N', 'T' }); be32(inner, static_cast<uint32_t>(prnt.size())); inner.insert(inner.end(), prnt.begin(), prnt.end());
        foot.insert(foot.end(), { 'F', 'O', 'O', 'T', 'F', 'O', 'R', 'M' }); be32(foot, static_cast<uint32_t>(inner.size())); foot.insert(foot.end(), inner.begin(), inner.end());
        file.insert(file.end(), { 'F', 'O', 'R', 'M' }); be32(file, static_cast<uint32_t>(foot.size())); file.insert(file.end(), foot.begin(), foot.end());
        return file;
    }

    struct FakeTerrain : public LotManager::TerrainQueries
    {
        FakeTerrain() { AxialBox b; b.setMin(Vector(0.0f, 2.0f, 0.0f)); b.setMax(Vector(8.0f, 2.5f, 8.0f)); box.setBox(b); }
        virtual int calculateChunkX(const Vector &p) const { return static_cast<int>(std::floor(p.x / 8.0f)); }
        virtual int calculateChunkZ(const Vector &p) const { return static_cast<int>(std::floor(p.z / 8.0f)); }
        virtual bool getWater(int, int) const { return false; }
        virtual const BoxExtent *getChunkExtent(const Vector &, bool) const { return &box; }
        BoxExtent box;
    };

    typedef std::tuple<int, int, int, int> Visit;       // lotX, lotZ, footprint x, footprint z

    std::vector<Visit> visits(const StructureFootprint &fp, int x, int z, RotationType rotation)
    {
        std::vector<Visit> v;
        StructurePlacementCamera::forEachFootprintLot(fp, x, z, rotation, [&v](int lx, int lz, int fx, int fz) { v.push_back(Visit(lx, lz, fx, fz)); });
        return v;
    }

    void testCellMapping()
    {
        std::printf("-- the footprint cell -> lot mapping of StructurePlacementCamera against LotManager::canPlace\n");
        struct Shape { int w, h, px, pz; };
        const Shape shapes[] = { { 3, 4, 1, 2 }, { 4, 2, 3, 0 }, { 1, 1, 0, 0 }, { 5, 3, 0, 2 }, { 2, 5, 1, 4 } };

        FakeTerrain terrain;
        LotManager::setTerrainQueries(&terrain);
        LotManager lots(16384.0f, 8.0f);
        StructureFootprint oneByOne;                         // the default 1 x 1 structure cell: an entry blocks exactly its lot
        int cellsChecked = 0;
        for (size_t s = 0; s < sizeof(shapes) / sizeof(shapes[0]); ++s)
        {
            const Shape &shape = shapes[s];
            for (int rotation = 0; rotation < 4; ++rotation)
            {
                const RotationType rot = static_cast<RotationType>(rotation);
                for (int cz = 0; cz < shape.h; ++cz)
                    for (int cx = 0; cx < shape.w; ++cx)
                    {
                        // a footprint with the one hard cell (cx, cz)
                        std::vector<std::string> rows(static_cast<size_t>(shape.h), std::string(static_cast<size_t>(shape.w), '.'));
                        rows[static_cast<size_t>(cz)][static_cast<size_t>(cx)] = 'H';
                        StructureFootprint fp;
                        Iff iff(makeFootprintFile(shape.w, shape.h, shape.px, shape.pz, 5.0f, 6.0f, rows));
                        fp.load(iff);
                        CHECK_EQ(fp.getLotType(cx, cz), LT_hard);

                        const int X = 100;
                        const int Z = 200;
                        // the lot the drawing assigns to the cell
                        std::vector<Visit> mapped;
                        const std::vector<Visit> all = visits(fp, X, Z, rot);
                        CHECK_EQ(all.size(), static_cast<size_t>(shape.w * shape.h));
                        for (size_t i = 0; i < all.size(); ++i)
                            if (std::get<2>(all[i]) == cx && std::get<3>(all[i]) == cz)
                                mapped.push_back(all[i]);
                        CHECK_EQ(mapped.size(), static_cast<size_t>(1));          // every cell is drawn exactly once
                        if (mapped.size() != 1)
                            continue;

                        // block each lot of the neighbourhood in turn: canPlace fails for exactly the mapped lot
                        std::set<std::pair<int, int>> failing;
                        for (int lz = Z - 8; lz <= Z + 8; ++lz)
                            for (int lx = X - 8; lx <= X + 8; ++lx)
                            {
                                Object *const blocker = new Object;
                                lots.addStructureFootprintEntry(*blocker, oneByOne, lx, lz, RT_0);
                                float height = 0.0f;
                                if (!lots.canPlace(&fp, X, Z, rot, height, false))
                                    failing.insert(std::make_pair(lx, lz));
                                lots.removeStructureFootprintEntry(*blocker);
                                delete blocker;
                            }
                        CHECK_EQ(failing.size(), static_cast<size_t>(1));
                        CHECK(failing.count(std::make_pair(std::get<0>(mapped[0]), std::get<1>(mapped[0]))) == 1);
                        ++cellsChecked;
                    }
            }
        }
        LotManager::setTerrainQueries(nullptr);
        std::printf("   %d (shape, rotation, cell) combinations checked\n", cellsChecked);
        CHECK_EQ(cellsChecked, 184);                        // 46 cells of the five shapes, four rotations

        // the order of the visits (the original's loops): RT_0 walks the rows of the lots from z - pivotZ with the footprint row counting down
        {
            StructureFootprint fp;
            Iff iff(makeFootprintFile(2, 2, 1, 0, 5.0f, 6.0f, std::vector<std::string>({ "HH", "HH" })));
            fp.load(iff);
            const std::vector<Visit> v = visits(fp, 10, 20, RT_0);
            const Visit expected[4] = { Visit(9, 20, 0, 1), Visit(10, 20, 1, 1), Visit(9, 21, 0, 0), Visit(10, 21, 1, 0) };
            CHECK_EQ(v.size(), static_cast<size_t>(4));
            for (size_t i = 0; i < v.size() && i < 4; ++i)
                CHECK(v[i] == expected[i]);
        }
    }

    // ---- recording hosts ----------------------------------------------------------------------------------------------------------------------------
    struct RecordingManagers : public CuiManagersHost
    {
        RecordingManagers() : lastHash(0) {}
        virtual NetworkId getPlayerNetworkId() { return NetworkId(900); }
        virtual uint32_t enqueueCommand(uint32_t hash, const NetworkId &target, const Unicode::String &params)
        {
            lastHash = hash;
            lastTarget = target;
            lastParams = params;
            ++count;
            return 0;
        }
        virtual uint32_t enqueueCommand(const std::string &name, const NetworkId &target, const Unicode::String &params)
        {
            lastName = name;
            lastTarget = target;
            lastParams = params;
            ++count;
            return 0;
        }
        uint32_t lastHash;
        std::string lastName;
        NetworkId lastTarget;
        Unicode::String lastParams;
        int count = 0;
    };

    UIMessage keyMessage(UIMessage::MessageType type, unsigned short key)
    {
        UIMessage m;
        m.Type = type;
        m.Keystroke = key;
        return m;
    }

    void testRotationKeys()
    {
        std::printf("-- SwgCuiStructurePlacement: the rotation keys\n");
        RotationType r = RT_0;
        // Page Up turns back: 0 -> 270 -> 180 -> 90 -> 0
        CHECK(SwgCuiStructurePlacement::updateRotation(r, keyMessage(UIMessage::KeyDown, UIMessage::PageUp)));
        CHECK_EQ(r, RT_270);
        CHECK(SwgCuiStructurePlacement::updateRotation(r, keyMessage(UIMessage::KeyDown, UIMessage::PageUp)));
        CHECK_EQ(r, RT_180);
        CHECK(SwgCuiStructurePlacement::updateRotation(r, keyMessage(UIMessage::KeyDown, UIMessage::PageUp)));
        CHECK_EQ(r, RT_90);
        CHECK(SwgCuiStructurePlacement::updateRotation(r, keyMessage(UIMessage::KeyDown, UIMessage::PageUp)));
        CHECK_EQ(r, RT_0);
        // Page Down turns forward: 0 -> 90 -> 180 -> 270 -> 0
        const RotationType forward[4] = { RT_90, RT_180, RT_270, RT_0 };
        for (int i = 0; i < 4; ++i)
        {
            CHECK(SwgCuiStructurePlacement::updateRotation(r, keyMessage(UIMessage::KeyDown, UIMessage::PageDown)));
            CHECK_EQ(r, forward[i]);
        }
        // the right mouse button turns forward as well, whatever the keystroke field says
        CHECK(SwgCuiStructurePlacement::updateRotation(r, keyMessage(UIMessage::RightMouseDown, 0)));
        CHECK_EQ(r, RT_90);
        // other keys and message types leave it alone
        CHECK(!SwgCuiStructurePlacement::updateRotation(r, keyMessage(UIMessage::KeyDown, UIMessage::Space)));
        CHECK(!SwgCuiStructurePlacement::updateRotation(r, keyMessage(UIMessage::KeyUp, UIMessage::PageDown)));
        CHECK(!SwgCuiStructurePlacement::updateRotation(r, keyMessage(UIMessage::LeftMouseDown, 0)));
        CHECK_EQ(r, RT_90);
        // a message that is both (Page Up on a right mouse down) applies both turns: back, then forward
        r = RT_180;
        CHECK(SwgCuiStructurePlacement::updateRotation(r, keyMessage(UIMessage::RightMouseDown, UIMessage::PageUp)));
        CHECK_EQ(r, RT_180);
    }

    void testServerCreate()
    {
        std::printf("-- SwgCuiStructurePlacement: the placeStructure command\n");
        // "%s %1.2f %1.2f %i": the deed id, the x and z of the location, the rotation
        CHECK_EQ(SwgCuiStructurePlacement::makePlaceStructureParameters(NetworkId(12345), Vector(100.126f, 5.0f, -3.5f), RT_270), std::string("12345 100.13 -3.50 3"));
        CHECK_EQ(SwgCuiStructurePlacement::makePlaceStructureParameters(NetworkId(1), Vector(0.0f, 9.0f, 0.004f), RT_0), std::string("1 0.00 0.00 0"));
        CHECK_EQ(SwgCuiStructurePlacement::makePlaceStructureParameters(NetworkId(4294967296LL), Vector(-0.005f, 0.0f, 1234.5f), RT_90), std::string("4294967296 -0.00 1234.50 1"));

        RecordingManagers managers;
        CuiManagersHost::setHost(&managers);
        SwgCuiStructurePlacement::serverCreate(NetworkId(777), Vector(10.5f, 0.0f, 20.25f), RT_180);
        CHECK_EQ(managers.count, 1);
        CHECK_EQ(managers.lastHash, Crc::normalizeAndCalculate("placeStructure"));
        CHECK(managers.lastTarget == NetworkId::cms_invalid);
        CHECK_EQ(N(managers.lastParams), std::string("777 10.50 20.25 2"));
        CuiManagersHost::setHost(nullptr);
    }

    // ---- the window ---------------------------------------------------------------------------------------------------------------------------------
    void testPlacementWindow()
    {
        std::printf("-- SwgCuiStructurePlacement: construction, setData failures, activation\n");
        installLocalization();
        CuiMediatorFactory::install();
        UIPage *const page = loadPage("<Page Name='top' Size='800,600'><Page Name='placement' Size='800,600'><Data Name='CodeData' cancelbutton='cancelbutton'/>"
                                      "<Button Name='cancelbutton'/></Page></Page>", "placement");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiStructurePlacement *const window = new SwgCuiStructurePlacement(*page);
        window->fetch();
        CHECK(page->IsSelectable());                                                         // the constructor makes the page and the cancel button selectable
        CHECK(window->getStructureObject() == nullptr && window->getStructureObjectTemplate() == nullptr && window->getStructureFootprint() == nullptr);

        // setData: an empty or missing name is a failure after the deed id was stored
        CHECK(!window->setData(NetworkId(55), ""));
        CHECK(window->getDeedNetworkId() == NetworkId(55));
        CHECK(!window->setData(NetworkId(56), nullptr));
        CHECK(window->getDeedNetworkId() == NetworkId(56));
        CHECK(window->getStructureSharedObjectTemplateName() == nullptr);

        // activation: the camera index is remembered, the placement camera (6) is selected, the rotation restarts; deactivation restores the view
        SwgCuiStructureHost::reset();
        int camera = 3;
        std::vector<int> set;
        SwgCuiStructureHost::services().getCurrentCameraIndex = [&camera](int &i) { i = camera; return true; };
        SwgCuiStructureHost::services().setCurrentCamera = [&camera, &set](int i) { set.push_back(i); camera = i; };
        window->activate();
        CHECK(window->isActive());
        CHECK_EQ(window->getOldView(), 3);
        CHECK_EQ(set.size(), static_cast<size_t>(1));
        CHECK_EQ(camera, 6);
        CHECK_EQ(window->getRotationType(), RT_0);
        CHECK(window->getPointerInputActive());
        CHECK(!window->getInputToggleActive());

        // the Escape key cancels (the message is consumed), another context is ignored, other messages pass
        CHECK(window->OnMessage(page, keyMessage(UIMessage::KeyDown, UIMessage::Space)));
        CHECK(window->isActive());
        UIPage *const other = loadPage("<Page Name='top2' Size='10,10'/>", nullptr);
        CHECK(window->OnMessage(other, keyMessage(UIMessage::KeyDown, UIMessage::Escape)));
        CHECK(window->isActive());
        CHECK(!window->OnMessage(page, keyMessage(UIMessage::KeyDown, UIMessage::Escape)));
        CHECK(!window->isActive());
        CHECK_EQ(set.size(), static_cast<size_t>(2));
        CHECK_EQ(camera, 3);                                                                 // the old view is back
        CHECK(!window->getPointerInputActive());

        // without a ground scene the activation does not touch the camera
        SwgCuiStructureHost::reset();
        window->activate();
        CHECK(window->isActive());
        // nor does it handle messages: returns true at once when Game::ms_scene is null, so Escape passes and the window stays
        CHECK(window->OnMessage(page, keyMessage(UIMessage::KeyDown, UIMessage::Escape)));
        CHECK(window->isActive());
        window->deactivate();
        SwgCuiStructureHost::reset();
        window->release();
        CuiMediatorFactory::remove();
    }

    void testHostWrappers()
    {
        std::printf("-- SwgCuiStructureHost: defaults log UNIMPLEMENTED once and answer neutrally\n");
        SwgCuiStructureHost::reset();
        CHECK(SwgCuiStructureHost::getPlacementCamera() == nullptr);
        int index = 7;
        CHECK(!SwgCuiStructureHost::getCurrentCameraIndex(index));
        CHECK(!SwgCuiStructureHost::isSinglePlayer());
        CHECK(!SwgCuiStructureHost::treeFileExists("x.pob"));
        CHECK(SwgCuiStructureHost::getGameWorkspace() == nullptr);
        SwgCuiStructureHost::setCurrentCamera(2);
        CHECK(SwgCuiStructureHost::unimplementedReports().size() >= 6);
        SwgCuiStructureHost::getPlacementCamera();
        const size_t n = SwgCuiStructureHost::unimplementedReports().size();
        SwgCuiStructureHost::getPlacementCamera();
        CHECK_EQ(SwgCuiStructureHost::unimplementedReports().size(), n);                       // once per text
        SwgCuiStructureHost::reset();
        CHECK(SwgCuiStructureHost::unimplementedReports().empty());
    }
}


namespace
{
    LONG WINAPI printCrash(EXCEPTION_POINTERS *info)
    {
        std::printf("CRASH %08lx at %p (module base %p)\n", info->ExceptionRecord->ExceptionCode, info->ExceptionRecord->ExceptionAddress, static_cast<void *>(GetModuleHandleA(nullptr)));
        std::fflush(stdout);
        return EXCEPTION_EXECUTE_HANDLER;
    }
    void printReport(int flags, const char *text) { std::printf("REPORT[%x] %s\n", flags, text); }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    SetUnhandledExceptionFilter(printCrash);
    FoundationDebug::setReportSink(printReport);
    testCellMapping();
    testRotationKeys();
    testServerCreate();
    testPlacementWindow();
    testHostWrappers();
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
