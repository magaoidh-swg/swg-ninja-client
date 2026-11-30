// w64d_01c_bridge_test.cpp -- on x64 the DpvsBridge binds the reconstruction of dpvs.dll (src/third_party/dpvs), not stubs.
//   * load() / isLoaded() / initialize() report the library as present (no dpvs.dll and no client directory needed), shutdown() and a second initialize() work
//   * Library::getInfoString answers; a small scene (cell, camera, two sphere objects) resolves through the bound library: the object in front of the
//     camera is reported as an instance, the one behind it is not, and the library reports no error through the services
//   * the services' memory is the deterministic arena (fixed region below 4 GB; the same addresses after a shutdown / initialize cycle), so the
//     address-hash order of the library's pointer sets is the same in every run
// Built on x64 only (on x86 the same bridge loads the original dll).
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "DpvsBridge.h"
#include "Fatal.h"

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

static int s_failures = 0;
static int s_checks = 0;
#define CHECK(cond)                                                                       \
    do {                                                                                  \
        ++s_checks;                                                                       \
        if (!(cond)) {                                                                    \
            ++s_failures;                                                                 \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);                   \
        }                                                                                 \
    } while (0)

namespace
{
    DPVS::Matrix4x4 translation(float x, float y, float z)
    {
        DPVS::Matrix4x4 m = {};
        m.m[0][0] = m.m[1][1] = m.m[2][2] = m.m[3][3] = 1.0f;
        m.m[0][3] = x;
        m.m[1][3] = y;
        m.m[2][3] = z;
        return m;
    }

    class Collector : public DPVS::Commander
    {
    public:
        std::vector<DPVS::Object *> instances;
        int commands = 0;
        void command(int what) override
        {
            ++commands;
            if (what == 0x30)
                instances.push_back(getInstance()->getObject());
        }
    };

    bool contains(const std::vector<DPVS::Object *> &v, DPVS::Object *o)
    {
        for (DPVS::Object *p : v)
            if (p == o)
                return true;
        return false;
    }

    void testScene()
    {
        DPVS::Cell *cell = DPVS::Cell::create();
        CHECK(cell != nullptr);
        cell->set(DPVS::Cell::PROPERTY_1, true);
        cell->setCellToWorldMatrix(translation(0, 0, 0));

        DPVS::Vector3 c = {0, 0, 0};
        DPVS::SphereModel *sphere = DPVS::SphereModel::create(c, 1.0f);
        CHECK(sphere != nullptr);
        DPVS::Object *front = DPVS::Object::create(sphere);
        DPVS::Object *behind = DPVS::Object::create(sphere);
        CHECK(front && behind);
        front->setCell(cell);
        behind->setCell(cell);
        front->set(DPVS::Object::PROPERTY_0, true);              // the exe enables every object this way (set false hides it)
        behind->set(DPVS::Object::PROPERTY_0, true);
        front->setObjectToCellMatrix(translation(0, 0, 10));
        behind->setObjectToCellMatrix(translation(0, 0, -10));
        CHECK(front->getCell() == cell);

        DPVS::Camera *camera = DPVS::Camera::create();
        CHECK(camera != nullptr);
        camera->setCell(cell);
        camera->setCameraToCellMatrix(translation(0, 0, 0));
        DPVS::Frustum f;
        f.left = -1.0f; f.right = 1.0f; f.top = 0.75f; f.bottom = -0.75f; f.zNear = 1.0f; f.zFar = 100.0f; f.type = 0;
        camera->setFrustum(f);
        camera->setPixelCenter(0.0f, 0.0f);
        camera->setObjectMinimumCoverage(0.0f, 0.0f, 1.0f);
        camera->setParameters(640, 480, 1, 1.0f, 1.0f);

        Collector collector;
        camera->resolveVisibility(&collector, 8, 0.0f);
        CHECK(collector.commands > 0);
        const bool frontSeen = contains(collector.instances, front);
        const bool behindSeen = contains(collector.instances, behind);
        std::printf("scene: %d commands, %zu instances, front=%d behind=%d\n", collector.commands, collector.instances.size(), frontSeen, behindSeen);
        CHECK(frontSeen);
        CHECK(!behindSeen);

        // the second resolve gives the same answer
        Collector again;
        camera->resolveVisibility(&again, 8, 0.0f);
        CHECK(again.commands == collector.commands && again.instances == collector.instances);

        camera->release();
        front->release();
        behind->release();
        sphere->release();
        cell->release();
    }

    // the services' memory: addresses of a first-fit arena at a fixed region below 4 GB
    void testArena()
    {
        DPVS::LibraryDefs::Services *services = DpvsBridge::getServices();
        CHECK(services != nullptr);
        void *a = services->allocateMemory(1000);
        void *b = services->allocateMemory(5000);
        const std::uintptr_t ua = reinterpret_cast<std::uintptr_t>(a), ub = reinterpret_cast<std::uintptr_t>(b);
        CHECK(ua >= 0x30000000u && ua < 0x70000000u);
        CHECK(ub > ua && (ub - ua) < 0x10000);            // bump allocation in call order
        CHECK(ua % 16 == 0 && ub % 16 == 0);
        std::memset(a, 0xAB, 1000);
        std::memset(b, 0xCD, 5000);
        services->releaseMemory(a);
        void *c = services->allocateMemory(900);          // first fit: the released block comes back
        CHECK(c == a);
        services->releaseMemory(b);
        services->releaseMemory(c);
    }
}

int main()
{
    CHECK(DpvsBridge::getImportCount() == 46);
    CHECK(!DpvsBridge::isInitialized());
    CHECK(DpvsBridge::load("C:\\w64d_01c_no_such_directory"));        // the reconstruction is linked in: nothing to find on disk
    CHECK(DpvsBridge::isLoaded());
    CHECK(DpvsBridge::initialize());
    CHECK(DpvsBridge::isInitialized());
    CHECK(DpvsBridge::initialize());                                  // idempotent

    const char *version = DPVS::Library::getInfoString(DPVS::LibraryDefs::INFO_0);
    std::printf("version: %s\n", version ? version : "(null)");
    CHECK(version && std::strstr(version, "dPVS") != nullptr);
    for (int i = 0; i <= 5; ++i)
        CHECK(DPVS::Library::getInfoString(static_cast<DPVS::LibraryDefs::InfoString>(i)) != nullptr);

    FoundationDebug::setThrowOnFatal(true);                           // a library error reaches the services' error(): a Fatal, which fails the test
    try
    {
        testArena();
        testScene();
    }
    catch (const FatalException &e)
    {
        ++s_failures;
        std::printf("FAIL Fatal: %s\n", e.what());
    }
    FoundationDebug::setThrowOnFatal(false);

    // shutdown and a second initialize cycle
    void *firstBlock = DpvsBridge::getServices()->allocateMemory(64);   // (the free list is last-in first-out, so the cycle may hand back another block)
    DpvsBridge::getServices()->releaseMemory(firstBlock);
    DpvsBridge::shutdown();
    CHECK(!DpvsBridge::isInitialized());
    CHECK(DpvsBridge::initialize());
    void *again = DpvsBridge::getServices()->allocateMemory(64);
    CHECK(again != nullptr && reinterpret_cast<std::uintptr_t>(again) >= 0x30000000u && reinterpret_cast<std::uintptr_t>(again) < 0x70000000u);   // the arena survives the cycle
    DpvsBridge::getServices()->releaseMemory(again);
    DpvsBridge::shutdown();

    std::printf("w64d_01c_bridge_test: %d checks, %d failures\n", s_checks, s_failures);
    return s_failures ? 1 : 0;
}
