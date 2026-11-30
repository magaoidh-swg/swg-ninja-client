// w25_03_container_owned_test -- SwgCuiInventoryContainer::getViewerForObject: the icon of an object of a container that is owned by the UI alters its object.
//
// The original: the viewer is made by CuiIconManager::createObjectIcon, which leaves the alter flag of the viewer off (setAlterObjects(0), the object is altered
// by whoever owns it), and then sets it when the byte at this + 0xfc is set (setAlterObjects(1)).  A container of the inventory (the objects are in a container of the player) keeps its icons
// unaltered; the datapad's draft schematics and poi tabs (SwgCuiDataStorage stores the flag) make every icon alter its object.  The 3D viewer is the recording stand-in of
// tests/inventory (its calls are listed in order).
#include "TestHarness.h"
#include "InventoryTestSupport.h"

#include "LocalMachineOptionManager.h"
#include "PerThreadData.h"
#include "SwgCuiInventoryContainer.h"

#include <cstdio>
#include <string>

using namespace InventoryTest;

namespace
{
    typedef SwgCuiInventoryContainer Container;

    const char *const kContainerDoc =
        "<Page Name='top' Size='800,600'><Page Name='inv' Size='400,300'>"
        "<Data Name='CodeData' capacityBar='cap.bar' capacityContainedLimitBar='cap.limit' capacityText='capText'/>"
        "<Text Name='label'/><Text Name='capText'/><Button Name='buttonUp'/><Button Name='buttonView'/>"
        "<Page Name='cap' Size='100,10'><Page Name='bar' Location='3,0' Size='10,5'/><Page Name='limit' Location='0,2' Size='10,5'/></Page>"
        "<Page Name='icons' Size='200,100'><Data Name='CodeData'/><VolumePage Name='volume' Size='200,100'/></Page>"
        "<Page Name='details' Size='200,100'><Data Name='CodeData'/><Table Name='table' Size='200,160'/></Page>"
        "</Page></Page>";

    // the last alter flag the viewer was given (-1: never)
    int lastAlter(const InvViewer &viewer)
    {
        int last = -1;
        for (size_t i = 0; i < viewer.calls.size(); ++i)
        {
            if (viewer.calls[i] == "alter:1")
                last = 1;
            else if (viewer.calls[i] == "alter:0")
                last = 0;
        }
        return last;
    }

    void testOwnedByUI()
    {
        std::printf("-- the icons of a container owned by the UI alter their objects\n");
        Env env;
        UIPage *const page = loadPage(kContainerDoc, "inv");
        CHECK(page != nullptr);
        if (!page)
            return;
        Container *const c = new Container(*page);
        c->fetch();
        CHECK(!c->isOwnedByUI());

        ScriptedProvider provider;
        c->setContainerProvider(&provider);
        ClientObject *const bag = makeObject("the bag");
        ClientObject *const alpha = makeObject("alpha");
        ClientObject *const beta = makeObject("beta");
        ClientObject *const gamma = makeObject("gamma");
        provider.container = bag;
        std::vector<ClientObject *> objects;
        objects.push_back(alpha);
        objects.push_back(beta);
        objects.push_back(gamma);
        provider.setObjects(objects);

        // a container of the inventory: the viewer was made by createObjectIcon with the alter flag off and stays that way
        CuiIconViewer *const viewerAlpha = c->getViewerForObject(*alpha, true);
        CHECK(viewerAlpha != nullptr);
        CHECK_EQ(static_cast<int>(env.iconHost.viewers.size()), 1);
        if (!env.iconHost.viewers.empty())
            CHECK_EQ(lastAlter(*env.iconHost.viewers[0]), 0);

        // owned by the UI: the viewers made from now on alter their objects (the one that exists is not touched: the flag is read when the viewer is made)
        c->setOwnedByUI(true);
        CHECK(c->isOwnedByUI());
        CuiIconViewer *const viewerBeta = c->getViewerForObject(*beta, true);
        CHECK(viewerBeta != nullptr && viewerBeta != viewerAlpha);
        CHECK_EQ(static_cast<int>(env.iconHost.viewers.size()), 2);
        if (env.iconHost.viewers.size() == 2)
        {
            CHECK_EQ(lastAlter(*env.iconHost.viewers[0]), 0);
            CHECK_EQ(lastAlter(*env.iconHost.viewers[1]), 1);
            // the order of the original: createObjectIcon's own alter(0) comes first, then the container's alter(1)
            const InvViewer &v = *env.iconHost.viewers[1];
            int firstAlter = -1, lastIndex = -1;
            for (size_t i = 0; i < v.calls.size(); ++i)
                if (v.calls[i] == "alter:0" || v.calls[i] == "alter:1")
                {
                    if (firstAlter < 0)
                        firstAlter = static_cast<int>(i);
                    lastIndex = static_cast<int>(i);
                }
            CHECK(firstAlter >= 0 && v.calls[static_cast<size_t>(firstAlter)] == "alter:0");
            CHECK(lastIndex > firstAlter && v.calls[static_cast<size_t>(lastIndex)] == "alter:1");
        }

        // switched off again: the next viewer does not alter
        c->setOwnedByUI(false);
        CuiIconViewer *const viewerGamma = c->getViewerForObject(*gamma, true);
        CHECK(viewerGamma != nullptr);
        if (env.iconHost.viewers.size() == 3)
            CHECK_EQ(lastAlter(*env.iconHost.viewers[2]), 0);

        c->clearViewers();
        c->release();
        CuiMediator::garbageCollect(true);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();   // the foundation services the libraries use
    PerThreadData::threadInstall();
    CurrentUserOptionManager::install();   // CuiIconManager::install registers its options
    FoundationDebug::setThrowOnFatal(true);
    try
    {
        testOwnedByUI();
    }
    catch (const std::exception &e)
    {
        std::printf("FAIL: uncaught exception: %s\n", e.what());
        return 1;
    }
    std::printf("w25_03_container_owned_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
