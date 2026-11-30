// w25_03_datapad_owned_test -- the datapad (SwgCuiDataStorage) marks the viewers of two of its tabs as owned by the UI.
//
// The original constructor stores `1` at +0xfc of the container viewer (SwgCuiInventoryContainer::m_ownedByUI) of the poi tab (view type 5) and of the draft schematics tab (view
// type 3), and only of those two; the waypoint tab (4) and the data tab (1) are not touched.  The flag makes getViewerForObject set the alter flag of the viewer of
// every icon (CuiWidget3dObjectListViewer::setAlterObjects): the objects of those two tabs belong to the window -- the draft schematic objects are made by
// DraftSchematicInfo and are in no world and no container -- so nothing else alters them.
// Expectations: the two stores of the flag come after the construction of the viewers of type 5 and 3.
#include "TestHarness.h"

#include "DatapadUiTestSupport.h"

#include "AbstractFile.h"
#include "CuiMediator.h"
#include "DatapadExternals.h"
#include "Fatal.h"
#include "LocalizationManager.h"
#include "SwgCuiDataStorage.h"
#include "UIPage.h"
#include "Unicode.h"

#include <cstdio>
#include <exception>
#include <string>
#include <vector>

namespace
{
    using namespace DpTest;

    // a viewer that remembers what the datapad stored in it
    class OwnedViewer : public FakeViewer
    {
    public:
        OwnedViewer(UIPage &page, int aType) : FakeViewer(page, aType), owned(false), ownedCalls(0) {}
        void setOwnedByUI(bool ownedByUI) override
        {
            owned = ownedByUI;
            ++ownedCalls;
        }
        bool owned;
        int ownedCalls;
    };

    struct OwnedHost : public TestHost
    {
        std::vector<OwnedViewer *> owners;
        SwgCuiDatapadViewer *createViewer(UIPage &page, int type) override
        {
            OwnedViewer *const v = new OwnedViewer(page, type);
            viewers.push_back(v);
            owners.push_back(v);
            return v;
        }
        SwgCuiContainerProvider *createDraftProvider() override { return nullptr; }   // the draft provider belongs to crafting (the viewers are what is looked at here)
    };

    struct NullFileFactory : AbstractFileFactory
    {
        AbstractFile *createFile(const char *, const char *) override { return nullptr; }
    };

    ClientObject *noDatapad() { return nullptr; }

    const char *const storagePageXml =
        "<Page Name='top' Size='800,600'><Page Name='ds' Size='800,600'>"
        "<Data Name='CodeData' capacityBar='capacityBar' capacityLabel='capacityLabel' capacityBarwp='capacityBarwp' capacityLabelwp='capacityLabelwp' tabs='tabs' "
        "buttonNewWaypoint='buttonNewWaypoint' checkWaypointCurrentPlanetOnly='cp' checkWaypointSingleWaypointMode='cs' checkWaypointShowWaypointIndicators='ci' "
        "info='info' containerWaypoints='cw' containerData='cd' containerPoi='cpoi' containerDraft='cdr'/>"
        "<Page Name='capacityBar' Size='200,10'/><Text Name='capacityLabel'/><Page Name='capacityBarwp' Size='200,10'/><Text Name='capacityLabelwp'/>"
        "<TabbedPane Name='tabs' Size='400,20'/><Button Name='buttonNewWaypoint'/><Checkbox Name='cp'/><Checkbox Name='cs'/><Checkbox Name='ci'/>"
        "<Page Name='info' Size='100,100'/><Page Name='cw' Size='100,100'/><Page Name='cd' Size='100,100'/><Page Name='cpoi' Size='100,100'/><Page Name='cdr' Size='100,100'/>"
        "</Page></Page>";

    void testOwnedViewers()
    {
        std::printf("-- SwgCuiDataStorage: the viewers of the poi and draft schematics tabs are owned by the UI\n");
        OwnedHost host;
        SwgCuiDatapadHost::setHost(&host);
        UIPage *const page = loadPage(storagePageXml, "ds");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiDataStorage *const ds = new SwgCuiDataStorage(*page);
        ds->fetch();

        CHECK_EQ(static_cast<int>(host.owners.size()), 4);
        if (host.owners.size() == 4)
        {
            CHECK_EQ(host.owners[0]->type, 4);                    // waypoints
            CHECK_EQ(host.owners[1]->type, 1);                    // data
            CHECK_EQ(host.owners[2]->type, 5);                    // poi
            CHECK_EQ(host.owners[3]->type, 3);                    // draft schematics
            CHECK(!host.owners[0]->owned && host.owners[0]->ownedCalls == 0);
            CHECK(!host.owners[1]->owned && host.owners[1]->ownedCalls == 0);
            CHECK(host.owners[2]->owned && host.owners[2]->ownedCalls == 1);
            CHECK(host.owners[3]->owned && host.owners[3]->ownedCalls == 1);
        }

        ds->release();
        CuiMediator::garbageCollect(true);
        SwgCuiDatapadHost::setHost(nullptr);
    }

    // a viewer that implements nothing of the flag keeps the old behaviour (the interface method has a default)
    void testDefaultViewer()
    {
        std::printf("-- a viewer without the flag\n");
        UIPage *const page = loadPage("<Page Name='top'><Page Name='p'/></Page>", "p");
        CHECK(page != nullptr);
        if (!page)
            return;
        FakeViewer viewer(*page, 3);
        SwgCuiDatapadViewer &base = viewer;
        base.setOwnedByUI(true);                                   // the default does nothing and does not fail
        CHECK(viewer.provider == nullptr);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    try
    {
        if (!LocalizationManager::isInstalled())
        {
            Unicode::UnicodeNarrowStringVector locales;
            locales.push_back("en");
            LocalizationManager::install(new NullFileFactory, locales, false);
        }
        DatapadExternals::hooks().getPlayerDatapad = &noDatapad;
        testOwnedViewers();
        testDefaultViewer();
    }
    catch (const std::exception &e)
    {
        std::printf("FAIL: uncaught exception: %s\n", e.what());
        return 1;
    }
    std::printf("w25_03_datapad_owned_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
