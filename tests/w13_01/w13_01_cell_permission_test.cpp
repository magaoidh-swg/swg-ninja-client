// w13_01_cell_permission_test -- UpdateCellPermissionMessage (GroundScene) reaches the real cell object: the handler looks the cell up by its network id
// (NetworkIdManager::getObjectById) and hands the permission to CellObject::setAccessAllowed -- here through the GroundSceneExternals seam, with a
// recording stand-in for the CellObject binding SetupClientGame installs.  The replay record of the message keeps its flag as before.  No client install is needed.
#include "Fatal.h"
#include "GameMessages.h"
#include "GroundSceneMessages.h"
#include "NetworkId.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "TestHarness.h"

#include <cstdint>
#include <cstdio>
#include <vector>

namespace
{
    struct Call
    {
        Object *cell;
        bool allowed;
    };
    std::vector<Call> g_calls;

    void recordAccess(Object &cell, bool allowed)
    {
        Call c = { &cell, allowed };
        g_calls.push_back(c);
    }

    GroundSceneMessages::Result send(GroundSceneMessages &world, bool allowed, int64_t cellId)
    {
        const UpdateCellPermissionMessage message(allowed, cellId);
        const Archive::ByteStream bytes = message.pack();
        return world.handleMessage(bytes.getBuffer(), bytes.getSize());
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();
    FoundationDebug::setThrowOnFatal(true);
    ObjectExternals::installSharedObjectHooks();

    GroundSceneExternals::resetHooks();
    GroundSceneExternals::hooks().cellSetAccessAllowed = &recordAccess;

    Object *const cell = new Object();
    cell->setNetworkId(NetworkId(0x1085fbLL));
    CHECK(NetworkIdManager::getObjectById(NetworkId(0x1085fbLL)) == cell);

    GroundSceneMessages world;

    // a permission for a cell that exists reaches the object, both ways
    CHECK(send(world, false, 0x1085fbLL) == GroundSceneMessages::Result::Handled);
    CHECK_EQ(g_calls.size(), static_cast<size_t>(1));
    if (!g_calls.empty())
    {
        CHECK(g_calls[0].cell == cell);
        CHECK(!g_calls[0].allowed);
    }
    CHECK(send(world, true, 0x1085fbLL) == GroundSceneMessages::Result::Handled);
    CHECK_EQ(g_calls.size(), static_cast<size_t>(2));
    if (g_calls.size() == 2)
        CHECK(g_calls[1].allowed);

    // an id without an object does nothing
    CHECK(send(world, false, 0x7777777LL) == GroundSceneMessages::Result::Handled);
    CHECK_EQ(g_calls.size(), static_cast<size_t>(2));

    // the default seam (no binding) reports UNIMPLEMENTED instead of failing
    GroundSceneExternals::resetHooks();
    CHECK(send(world, true, 0x1085fbLL) == GroundSceneMessages::Result::Handled);
    CHECK_EQ(g_calls.size(), static_cast<size_t>(2));

    delete cell;
    std::printf("w13_01_cell_permission_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
