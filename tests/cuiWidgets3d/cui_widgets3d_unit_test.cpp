// cui_widgets3d_unit_test -- behaviour of the helpers of the CUI 3D object widgets with hand-derived expectations:
//   A  CuiWidget3d helpers: wrapAngle, angleDifference, transformBoxCorners
//   B  CuiInventoryState: key order, file name, the .inv image / reader, saveState / loadState / save
//      through the real file system (a scratch directory under %TEMP%, never the client directory)
#include "TestHarness.h"
#include "Cui3dTestSupport.h"

#include "CachedNetworkId.h"
#include "CuiInventoryState.h"
#include "CuiWidget3dCommon.h"
#include "CuiWidget3dObjectListViewer.h"
#include "NetworkId.h"
#include "Object.h"
#include "ObjectExternals.h"

#include <direct.h>
#include <process.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    uint32_t bits(float f) { uint32_t u; std::memcpy(&u, &f, 4); return u; }

    // ---- A ---------------------------------------------------------------------------------------------------------------------------------------------------
    void testAngles()
    {
        std::printf("-- A wrapAngle / angleDifference / transformBoxCorners\n");
        const float twoPi = 6.2831855f;
        CHECK(bits(CuiWidget3d::wrapAngle(0.0f)) == bits(0.0f));
        CHECK(bits(CuiWidget3d::wrapAngle(1.0f)) == bits(1.0f));
        CHECK(bits(CuiWidget3d::wrapAngle(twoPi)) == bits(twoPi));                  // exactly 2 pi stays (the compare is a > 2pi)
        CHECK(std::fabs(CuiWidget3d::wrapAngle(-1.0f) - (twoPi - 1.0f)) < 1e-5f);
        CHECK(std::fabs(CuiWidget3d::wrapAngle(7.0f) - (7.0f - twoPi)) < 1e-5f);
        CHECK(std::fabs(CuiWidget3d::wrapAngle(-13.0f) - (-13.0f + 3.0f * twoPi)) < 1e-4f);
        for (int i = -50; i <= 50; ++i)
        {
            const float w = CuiWidget3d::wrapAngle(static_cast<float>(i) * 0.37f);
            CHECK(w >= 0.0f && w <= twoPi);
        }
        CHECK(std::fabs(CuiWidget3d::angleDifference(0.5f, 0.25f) - 0.25f) < 1e-6f);
        CHECK(std::fabs(CuiWidget3d::angleDifference(0.1f, twoPi - 0.1f) - 0.2f) < 1e-5f);     // across the wrap: the short way
        CHECK(std::fabs(CuiWidget3d::angleDifference(twoPi - 0.1f, 0.1f) + 0.2f) < 1e-5f);
        CHECK(std::fabs(CuiWidget3d::angleDifference(3.0f, 0.0f) - 3.0f) < 1e-6f);

        float box[6] = { -1.0f, -2.0f, -3.0f, 1.0f, 2.0f, 3.0f };
        const float identity[12] = { 1, 0, 0, 10, 0, 1, 0, 20, 0, 0, 1, 30 };
        CuiWidget3dObjectListViewer::transformBoxCorners(box, identity);
        CHECK(box[0] == 9.0f && box[1] == 18.0f && box[2] == 27.0f && box[3] == 11.0f && box[4] == 22.0f && box[5] == 33.0f);
        float box2[6] = { 0.0f, 0.0f, 0.0f, 2.0f, 1.0f, 1.0f };
        const float yaw90[12] = { 0, 0, 1, 0, 0, 1, 0, 0, -1, 0, 0, 0 };            // x' = z, z' = -x
        CuiWidget3dObjectListViewer::transformBoxCorners(box2, yaw90);
        CHECK(box2[0] == 0.0f && box2[1] == 0.0f && box2[2] == -2.0f && box2[3] == 1.0f && box2[4] == 1.0f && box2[5] == 0.0f);
    }

    // ---- B ---------------------------------------------------------------------------------------------------------------------------------------------------
    std::string g_loginId, g_cluster;
    NetworkId g_pathId;
    bool g_hasPlayer = true;
    NetworkId g_playerId;

    bool hostGetPlayerPath(std::string &loginId, std::string &cluster, NetworkId &id)
    {
        if (!g_hasPlayer)
            return false;
        loginId = g_loginId;
        cluster = g_cluster;
        id = g_pathId;
        return true;
    }
    bool hostGetPlayerId(NetworkId &id)
    {
        if (!(g_playerId == NetworkId::cms_invalid))
        {
            id = g_playerId;
            return true;
        }
        return false;
    }

    bool readWhole(const std::string &name, std::vector<unsigned char> &out)
    {
        std::FILE *f = std::fopen(name.c_str(), "rb");
        if (!f)
            return false;
        unsigned char buffer[4096];
        size_t n;
        out.clear();
        while ((n = std::fread(buffer, 1, sizeof(buffer), f)) > 0)
            out.insert(out.end(), buffer, buffer + n);
        std::fclose(f);
        return true;
    }

    void testInventoryState()
    {
        std::printf("-- B CuiInventoryState\n");
        using namespace CuiInventoryState;
        ObjectExternals::installContainerHooks();                     // NetworkIdManager add / remove (CachedNetworkId::getObject)

        // the map order: login id, then cluster, then the id
        Key a; a.loginId = "abc"; a.cluster = "x"; a.id = NetworkId(static_cast<NetworkId::NetworkIdType>(5));
        Key b = a; b.loginId = "abd";
        Key c = a; c.cluster = "y";
        Key d = a; d.id = NetworkId(static_cast<NetworkId::NetworkIdType>(6));
        Key e = a; e.loginId = "ab";                                      // a prefix sorts first
        CHECK(a < b && !(b < a));
        CHECK(a < c && !(c < a));
        CHECK(a < d && !(d < a));
        CHECK(e < a && !(a < e));
        CHECK(!(a < a));
        Key n = a; n.id = NetworkId(static_cast<NetworkId::NetworkIdType>(-1));
        CHECK(n < a);                                                     // signed 64-bit compare

        // the file name
        std::string fileName;
        CHECK(buildFileName(a, fileName));
        CHECK(fileName == "profiles/abc/x/5.inv");
        Key empty1 = a; empty1.loginId.clear();
        Key empty2 = a; empty2.cluster.clear();
        Key invalid = a; invalid.id = NetworkId::cms_invalid;
        fileName = "unchanged";
        CHECK(!buildFileName(empty1, fileName) && !buildFileName(empty2, fileName) && !buildFileName(invalid, fileName));
        CHECK(fileName == "unchanged");

        // the image: FORM INVS { FORM 0000 { DATA { "abc\0x\05\0" ids } } }
        Value v;
        v.containers.push_back(CachedNetworkId(NetworkId(static_cast<NetworkId::NetworkIdType>(1234567890123LL))));
        v.containers.push_back(CachedNetworkId(NetworkId(static_cast<NetworkId::NetworkIdType>(-7))));
        const std::vector<unsigned char> image = buildIffImage(a, v);
        const char payload[] = "abc\0x\0" "5\0" "1234567890123\0-7";
        const size_t payloadSize = sizeof(payload);                       // includes the final NUL
        CHECK(image.size() == 12 + 12 + 8 + payloadSize);
        CHECK(std::memcmp(image.data(), "FORM", 4) == 0 && std::memcmp(image.data() + 8, "INVS", 4) == 0);
        CHECK(std::memcmp(image.data() + 12, "FORM", 4) == 0 && std::memcmp(image.data() + 20, "0000", 4) == 0);
        CHECK(std::memcmp(image.data() + 24, "DATA", 4) == 0);
        CHECK(image[28] == 0 && image[29] == 0 && image[30] == 0 && image[31] == payloadSize);
        CHECK(std::memcmp(image.data() + 32, payload, payloadSize) == 0);
        CHECK(image[4] == 0 && image[7] == static_cast<unsigned char>(4 + 12 + 8 + payloadSize));
        CHECK(validateIffStructure(image.data(), static_cast<int>(image.size())));
        CHECK(!validateIffStructure(image.data(), static_cast<int>(image.size()) - 1));

        Value back;
        CHECK(readIffImage(image, a, back) == RR_ok);
        CHECK(back.containers.size() == 2 && back.containers[0].getNetworkId() == v.containers[0].getNetworkId() && back.containers[1].getNetworkId() == v.containers[1].getNetworkId());
        Value other;
        CHECK(readIffImage(image, b, other) == RR_mismatch && other.containers.empty());
        Key upper = a;                                                    // the stored strings are compared lower cased
        std::vector<unsigned char> upperImage = buildIffImage(a, v);
        upperImage[32] = 'A';
        Value up;
        CHECK(readIffImage(upperImage, upper, up) == RR_ok);
        std::vector<unsigned char> notInvs = image;
        std::memcpy(notInvs.data() + 8, "XXXX", 4);
        Value nv;
        CHECK(readIffImage(notInvs, a, nv) == RR_notInventoryState);
        std::vector<unsigned char> badInner = image;
        std::memcpy(badInner.data() + 20, "0001", 4);
        CHECK(readIffImage(badInner, a, nv) == RR_invalid);

        // save / load through the file system, in a scratch directory (the original writes relative to the working directory)
        char tmp[512];
        const char *t = std::getenv("TEMP");
        std::snprintf(tmp, sizeof(tmp), "%s\\cui_widgets3d_unit_%d", t ? t : ".", _getpid());
        _mkdir(tmp);
        char saved[1024];
        CHECK(_getcwd(saved, sizeof(saved)) != nullptr);
        CHECK(_chdir(tmp) == 0);

        clearForTesting();
        host().getPlayerPath = &hostGetPlayerPath;
        host().getPlayerId = &hostGetPlayerId;
        g_loginId = "MyLogin";
        g_cluster = "Bria";
        g_pathId = NetworkId(static_cast<NetworkId::NetworkIdType>(111));
        g_playerId = NetworkId(static_cast<NetworkId::NetworkIdType>(222));   // Game::getPlayer wins over the path id
        const Key key = makeKey();
        CHECK(key.loginId == "mylogin" && key.cluster == "bria" && key.id == g_playerId);

        Object *o1 = new Object();
        o1->setNetworkId(NetworkId(static_cast<NetworkId::NetworkIdType>(9001)));
        Object *o2 = new Object();
        o2->setNetworkId(NetworkId(static_cast<NetworkId::NetworkIdType>(9002)));
        ObjectWatcherVector open;
        open.push_back(Watcher<Object>(o2));
        open.push_back(Watcher<Object>(o1));
        saveState(open);
        CHECK(needsSaveForTesting());
        CHECK(stateMapForTesting().size() == 1 && stateMapForTesting().begin()->second.needsSave);
        save();
        CHECK(!needsSaveForTesting() && !stateMapForTesting().begin()->second.needsSave);
        std::vector<unsigned char> onDisk;
        CHECK(readWhole("profiles/mylogin/bria/222.inv", onDisk));
        Value expected;
        expected.containers.push_back(CachedNetworkId(*o2));
        expected.containers.push_back(CachedNetworkId(*o1));
        CHECK(onDisk == buildIffImage(key, expected));

        // a fresh process: the map is empty, the state comes from the file; ids whose object does not exist are dropped
        clearForTesting();
        delete o1;
        ObjectWatcherVector loaded;
        loadState(loaded);
        CHECK(loaded.size() == 1 && loaded[0].getPointer() == o2);
        CHECK(stateMapForTesting().size() == 1 && !stateMapForTesting().begin()->second.needsSave);
        CHECK(stateMapForTesting().begin()->second.containers.size() == 2);   // the entry keeps both ids
        // a second load uses the map, not the file
        std::remove("profiles/mylogin/bria/222.inv");
        loaded.clear();
        loadState(loaded);
        CHECK(loaded.size() == 1);

        // no player: the key has empty strings and the invalid id, nothing is written
        clearForTesting();
        g_hasPlayer = false;
        saveState(open);
        save();
        CHECK(!needsSaveForTesting());
        ObjectWatcherVector none;
        loadState(none);
        CHECK(none.size() == 1u && none[0].getPointer() == o2);            // the (invalid) key's entry from saveState above
        g_hasPlayer = true;
        delete o2;

        CHECK(_chdir(saved) == 0);
        std::remove((std::string(tmp) + "\\profiles\\mylogin\\bria\\222.inv").c_str());
        _rmdir((std::string(tmp) + "\\profiles\\mylogin\\bria").c_str());
        _rmdir((std::string(tmp) + "\\profiles\\mylogin").c_str());
        _rmdir((std::string(tmp) + "\\profiles").c_str());
        _rmdir(tmp);
        clearForTesting();
        host() = Host();
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    Cui3dTest::installEnvironment();
    testAngles();
    testInventoryState();
    std::printf("cui_widgets3d_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
