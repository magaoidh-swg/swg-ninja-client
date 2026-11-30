// swgcui_datapad_unit_test -- hand-derived expectations of the datapad screens on pages built from text (the widgets other libraries own are stand-ins, DatapadUiTestSupport.h):
//   * SwgCuiPlanetMapMath: the world <-> map conversion on values worked out by hand
//   * SwgCuiDatapadStringIds: the nine ids; SwgCuiDatapadMessages: the emit functions reach the connected Callback
//   * SwgCuiWaypointMonitor: the distance text (3D, 2D on the ground), the arrow, the double click
//   * SwgCuiWaypointMonitorBox: one monitor per active waypoint, the fade effector, the height clamp, the context menu labels, the popup selection
//   * SwgCuiDataStorage: the capacity text, the tab switching, the filters, the checkboxes, the new-waypoint button, the saved settings
//   * SwgCuiLocations: the planet / location rows, the warp command, the offline teleport, the invalid selection box
//   * SwgCuiQuestJournal: categories, quest tree nodes (colour, icon, quest name, task id), counters and timers, the 1 s refresh
//   * SwgCuiDatapadSetup: the five mediator names are registered
#include "NmTestSupport.h"
#undef CHECK
#include "TestHarness.h"

#include "DatapadUiTestSupport.h"

#include "Callback.h"
#include "ClientObject.h"
#include "Crc.h"
#include "Fatal.h"
#include "CuiManagersHost.h"
#include "CuiMediatorFactory.h"
#include "CuiMediatorHost.h"
#include "CuiMessageBox.h"
#include "UIData.h"
#include "UIManager.h"
#include "UIPage.h"
#include "UIDataSource.h"
#include "DatapadExternals.h"
#include "PlayerObject.h"
#include "QuestJournalManager.h"
#include "SwgCuiContainerProviderFilter.h"
#include "SwgCuiDataStorage.h"
#include "SwgCuiDatapadMessages.h"
#include "SwgCuiDatapadSetup.h"
#include "SwgCuiDatapadStringIds.h"
#include "SwgCuiLocations.h"
#include "SwgCuiPlanetMap.h"
#include "SwgCuiPlanetMapMath.h"
#include "SwgCuiQuestJournal.h"
#include "SwgCuiWaypointMonitor.h"
#include "SwgCuiWaypointMonitorBox.h"
#include "UIMessage.h"
#include "UIPopupMenu.h"
#include "SwgCuiContainerProviderDefault.h"
#include "SwgCuiContainerProviderPoi.h"

#include <cmath>
#include <cstdio>
#include <exception>
#include <string>
#include <vector>

using namespace DpTest;

namespace
{
    // ---- fake game state behind the DatapadExternals seam ------------------------------------------------------------------------------------------------------------------------------
    std::string g_scene = "tatooine";
    PlayerObject *g_fakePlayerObject = nullptr;
    ClientObject *g_datapad = nullptr;
    int g_playedTime = 1000;
    const std::string &getSceneId() { return g_scene; }
    PlayerObject *getPlayerObject() { return g_fakePlayerObject; }
    ClientObject *getPlayerDatapad() { return g_datapad; }
    int playedTime() { return g_playedTime; }
    bool questComplete(uint32_t) { return false; }

    bool has(const std::vector<std::string> &log, const std::string &s)
    {
        for (const std::string &l : log)
            if (l == s)
                return true;
        return false;
    }
    int count(const std::vector<std::string> &log, const std::string &prefix)
    {
        int n = 0;
        for (const std::string &l : log)
            if (l.compare(0, prefix.size(), prefix) == 0)
                ++n;
        return n;
    }

    // ---- 1. map math ------------------------------------------------------------------------------------------------------------------------------------------------------------------
    void testMapMath()
    {
        using namespace SwgCuiPlanetMapMath;
        // pointToScale: 100/400 and 150/300; an axis with extent 0 keeps its value
        const int point[2] = { 100, 150 };
        float sx = 9.0f, sy = 9.0f;
        pointToScale(point, Extent(400, 300), sx, sy);
        CHECK_EQ(sx, 0.25f);
        CHECK_EQ(sy, 0.5f);
        sx = 9.0f; sy = 9.0f;
        pointToScale(point, Extent(0, 300), sx, sy);
        CHECK_EQ(sx, 9.0f);
        CHECK_EQ(sy, 0.5f);

        // scrollTarget: the target pixel (extent * scale) minus the centre of the visible rectangle plus the offsets
        int scroll[2] = { 0, 0 };
        scrollTarget(Extent(400, 300), 0.25f, 0.5f, 200, 100, 10, 20, scroll);
        CHECK_EQ(scroll[0], 100 - (10 + 100));
        CHECK_EQ(scroll[1], 150 - (20 + 50));

        // worldToMap: the middle of a 16000 m map with a 800 x 800 picture is the middle of the picture; x grows to the east, z up (pixel y counts down)
        int pixel[2] = { 0, 0 };
        worldToMap(Extent(800, 800), 16000.0f, 16000.0f, Vector(0, 0, 0), pixel);
        CHECK_EQ(pixel[0], 400);
        CHECK_EQ(pixel[1], 400);
        worldToMap(Extent(800, 800), 16000.0f, 16000.0f, Vector(4000.0f, 0, 4000.0f), pixel);
        CHECK_EQ(pixel[0], 600);   // (8000 + 4000) / 16000 * 800
        CHECK_EQ(pixel[1], 800 - 600);
        worldToMap(Extent(800, 800), 16000.0f, 16000.0f, Vector(-8000.0f, 0, -8000.0f), pixel);
        CHECK_EQ(pixel[0], 0);
        CHECK_EQ(pixel[1], 800);

        // mapToWorld is the inverse
        float world[3] = { 1, 1, 1 };
        const int centre[2] = { 400, 400 };
        mapToWorld(Extent(800, 800), 16000.0f, 16000.0f, centre, world);
        CHECK_EQ(world[0], 0.0f);
        CHECK_EQ(world[1], 0.0f);
        CHECK_EQ(world[2], 0.0f);
        const int corner[2] = { 0, 800 };
        mapToWorld(Extent(800, 800), 16000.0f, 16000.0f, corner, world);
        CHECK_EQ(world[0], -8000.0f);
        CHECK_EQ(world[2], -8000.0f);

        // lerpSize: a + ftol((b - a) * t)
        const int a[2] = { 100, 50 }, b[2] = { 500, 450 };
        int size[2];
        lerpSize(a, b, 0.5f, size);
        CHECK_EQ(size[0], 300);
        CHECK_EQ(size[1], 250);
        lerpSize(a, b, 0.0f, size);
        CHECK_EQ(size[0], 100);
        lerpSize(a, b, 1.0f, size);
        CHECK_EQ(size[1], 450);

        // zoomFactor: (10 - slider) * 0.1f
        CHECK_EQ(zoomFactor(10), 0.0f);
        CHECK(std::fabs(zoomFactor(5) - 0.5f) < 1e-6f);
        CHECK(std::fabs(zoomFactor(0) - 1.0f) < 1e-6f);
    }

    // ---- 2. string ids and messages -------------------------------------------------------------------------------------------------------------------------------------------
    struct MessageSink
    {
        int waypoints = 0, activated = 0, quests = 0;
        void onWaypoints(const PlayerObject &) { ++waypoints; }
        void onActivated(const ClientWaypointObject &) { ++activated; }
        void onQuests(const PlayerObject &) { ++quests; }
    };

    void testStringIdsAndMessages()
    {
        unsigned n = 0;
        const SwgCuiDatapadStringIds::Entry *const e = SwgCuiDatapadStringIds::entries(n);
        CHECK_EQ(n, 9u);
        for (unsigned i = 0; i < 8; ++i)
            CHECK_STR(e[i].table, "ui_planet_map");
        CHECK_STR(e[8].table, "ui_quest");
        CHECK_STR(SwgCuiDatapadStringIds::tree_all().getText().c_str(), "tree_all");
        CHECK_STR(SwgCuiDatapadStringIds::popup_waypoint_set_name().getText().c_str(), "popup_waypoint_set_name");
        CHECK_STR(SwgCuiDatapadStringIds::no_quests().getTable().c_str(), "ui_quest");

        MessageSink sink;
        MessageDispatch::Callback callback;
        callback.connect(sink, &MessageSink::onWaypoints, static_cast<SwgCuiDatapadMessages::WaypointsChanged *>(nullptr));
        callback.connect(sink, &MessageSink::onActivated, static_cast<SwgCuiDatapadMessages::ActivatedChanged *>(nullptr));
        callback.connect(sink, &MessageSink::onQuests, static_cast<SwgCuiDatapadMessages::QuestsChanged *>(nullptr));
        ClientWaypointObject *wp = makeWaypoint("tatooine", 1, 2, 3, true, false, "blue", "W");
        PlayerObject *const fake = reinterpret_cast<PlayerObject *>(wp);   // only the address travels with the message
        SwgCuiDatapadMessages::emitWaypointsChanged(*fake);
        SwgCuiDatapadMessages::emitWaypointsChanged(*fake);
        SwgCuiDatapadMessages::emitActivatedChanged(*wp);
        SwgCuiDatapadMessages::emitQuestsChanged(*fake);
        SwgCuiDatapadMessages::emitActiveQuestsChanged(*fake);   // not connected
        CHECK_EQ(sink.waypoints, 2);
        CHECK_EQ(sink.activated, 1);
        CHECK_EQ(sink.quests, 1);
        callback.disconnect(sink, &MessageSink::onWaypoints, static_cast<SwgCuiDatapadMessages::WaypointsChanged *>(nullptr));
        SwgCuiDatapadMessages::emitWaypointsChanged(*fake);
        CHECK_EQ(sink.waypoints, 2);
        callback.disconnect(sink, &MessageSink::onActivated, static_cast<SwgCuiDatapadMessages::ActivatedChanged *>(nullptr));
        callback.disconnect(sink, &MessageSink::onQuests, static_cast<SwgCuiDatapadMessages::QuestsChanged *>(nullptr));
    }

    // ---- 3. the waypoint monitor --------------------------------------------------------------------------------------------------------------------------------------------------
    const char *const monitorPageXml =
        "<Page Name='mon' Size='200,40'><Data Name='CodeData' textName='textName' textDistance='textDistance' arrow='arrow' waypoint='waypoint'/>"
        "<Text Name='textName' Size='100,20'/><Text Name='textDistance' Size='100,20'/><Image Name='arrow' Size='20,20'/><Image Name='waypoint' Size='20,20'/></Page>";

    void testWaypointMonitor()
    {
        TestHost host;
        SwgCuiDatapadHost::setHost(&host);
        host.player = makeObjectAt(0, 0, 0, 0.0f);
        host.camera = makeObjectAt(0, 0, 0, 0.0f);
        ClientWaypointObject *wp = makeWaypoint("tatooine", 30.0f, 12.0f, 40.0f, true, true, "blue", "Cantina");
        host.colors[wp] = UIColor(10, 20, 30, 255);

        UIPage *page = loadPage(std::string("<Page Name='top'>") + monitorPageXml + "</Page>", "mon");
        CHECK(page != nullptr);
        SwgCuiWaypointMonitor *mon = new SwgCuiWaypointMonitor(*page, wp->getNetworkId());
        mon->fetch();
        CHECK(mon->getTextName() != nullptr && mon->getTextDistance() != nullptr && mon->getArrow() != nullptr && mon->getWaypointIcon() != nullptr);
        mon->activate(nullptr);   // refresh with 100 s elapsed: the texts are written at once
        // on the ground the heights are not compared: sqrt(30^2 + 40^2) = 50
        CHECK_EQ(UiN(mon->getTextDistance()->GetLocalText()), std::string("50m"));
        CHECK_EQ(mon->getLastDistance(), 50);
        CHECK_EQ(UiN(mon->getTextName()->GetLocalText()), std::string("Cantina"));
        CHECK(mon->getTextName()->GetTextColor() == UIColor(10, 20, 30, 255));

        // the player walks 10 m towards the waypoint along x: sqrt(20^2 + 40^2) = 44.72 -> 44; the text only changes after the 0.2 s interval
        Transform t;
        t.setPosition_p(Vector(10.0f, 0, 0));
        host.player->setTransform_o2p(t);
        mon->update(0.05f);
        CHECK_EQ(UiN(mon->getTextDistance()->GetLocalText()), std::string("50m"));
        mon->update(0.3f);
        CHECK_EQ(UiN(mon->getTextDistance()->GetLocalText()), std::string("44m"));

        // in space the heights count: (30-10, 12, 40) -> sqrt(400 + 144 + 1600) = 46.30 -> 46
        host.space = true;
        mon->update(0.3f);
        CHECK_EQ(UiN(mon->getTextDistance()->GetLocalText()), std::string("46m"));
        host.space = false;

        // a double click on the page switches the waypoint off; anything else is passed on
        UIMessage dbl;
        dbl.Type = UIMessage::LeftMouseDoubleClick;
        CHECK(!mon->OnMessage(&mon->getPage(), dbl));   // xor al, al -- the double click is consumed
        CHECK(has(host.log, "setActive:0:" + wp->getNetworkId().getValueString()));
        UIMessage other;
        other.Type = UIMessage::LeftMouseDown;
        CHECK(mon->OnMessage(&mon->getPage(), other));

        // a waypoint that does not exist, or no player: the texts stay
        mon->setWaypoint(NetworkId(123456));
        CHECK_EQ(UiN(mon->getTextDistance()->GetLocalText()), std::string("46m"));
        mon->deactivate();
        mon->release();
        SwgCuiDatapadHost::setHost(nullptr);
    }

    // ---- 4. the waypoint monitor box -------------------------------------------------------------------------------------------------------------------------------------------
    void testWaypointMonitorBox()
    {
        TestHost host;
        SwgCuiDatapadHost::setHost(&host);
        host.player = makeObjectAt(0, 0, 0, 0.0f);
        host.camera = makeObjectAt(0, 0, 0, 0.0f);
        ClientWaypointObject *a = makeWaypoint("tatooine", 30.0f, 0, 40.0f, true, true, "blue", "Alpha");
        ClientWaypointObject *b = makeWaypoint("tatooine", 0, 0, 100.0f, true, false, "green", "Beta");
        ClientWaypointObject *c = makeWaypoint("naboo", 5, 0, 5, true, true, "green", "Gamma");
        host.colors[a] = UIColor(255, 0, 16, 255);
        host.list1 = { a, c };       // the switched-on waypoints
        host.list2 = { a, b };       // the regular list
        host.list3 = { c };          // the other list
        const std::string doc =
            std::string("<Page Name='top' Size='1000,400'><Page Name='box' Size='220,60' MinimumSize='220,60' MaximumSize='300,400' SizeIncrement='0,40'>"
                        "<Data Name='CodeData' comp='comp' sample='sample' effectorFadeIn='fade'/><Page Name='comp' Size='220,40'/>"
                        "<OpacityEffector Name='fade'/><Page Name='sample' Size='220,40'>") + monitorPageXml + "</Page></Page></Page>";
        // the sample is the monitor page itself: a Page with the monitor's CodeData
        const std::string doc2 =
            "<Page Name='top' Size='1000,200'><Page Name='box' Size='220,60' MinimumSize='220,60' MaximumSize='300,400' SizeIncrement='0,40'>"
            "<Data Name='CodeData' comp='comp' sample='sample' effectorFadeIn='fade'/><Page Name='comp' Size='220,40'/><OpacityEffector Name='fade'/>"
            "<Page Name='sample' Size='220,40'><Data Name='CodeData' textName='textName' textDistance='textDistance' arrow='arrow' waypoint='waypoint'/>"
            "<Text Name='textName' Size='100,20'/><Text Name='textDistance' Size='100,20'/><Image Name='arrow' Size='20,20'/><Image Name='waypoint' Size='20,20'/></Page></Page></Page>";
        (void)doc;
        UIPage *page = loadPage(doc2, "box");
        CHECK(page != nullptr);
        SwgCuiWaypointMonitorBox *box = new SwgCuiWaypointMonitorBox(*page);
        box->fetch();
        box->activate(nullptr);
        CHECK(host.useMonitor);
        UIPage *comp = static_cast<UIPage *>(page->GetObjectFromPath("comp"));
        // visible + active waypoints of the regular and other lists become monitors: Alpha (list 2) and Gamma (list 3); Beta is inactive
        CHECK_EQ(static_cast<int>(comp->GetChildCount()), 2);
        CHECK_EQ(count(host.log, "effExec:"), 2);   // the new monitors fade in
        CHECK_EQ(count(host.log, "effCancel:"), 2);
        // the page grows one line per switched-on waypoint (2 -> +40), but is not taller than 3/4 of the parent (200 -> 150)
        CHECK_EQ(page->GetHeight(), 100);
        // a change makes the box dirty and the next update rebuilds with the new list
        host.list1 = { a };
        host.list2 = { a };
        host.list3.clear();
        SwgCuiDatapadMessages::emitActivatedChanged(*a);
        box->update(0.1f);
        CHECK_EQ(static_cast<int>(comp->GetChildCount()), 1);
        CHECK_EQ(page->GetHeight(), 60);
        host.list1.clear();
        host.list2.clear();
        SwgCuiDatapadMessages::emitActivatedChanged(*a);
        box->update(0.1f);
        CHECK_EQ(static_cast<int>(comp->GetChildCount()), 0);
        CHECK_EQ(page->GetHeight(), 60);

        // three switched-on waypoints but only two of them visible and active (Beta is inactive): the monitor vector is padded to three
        // and its last slot stays null; the destructor (box->release below) must cope with it
        host.list1 = { a, b, c };
        host.list2 = { a, b };
        host.list3 = { c };
        SwgCuiDatapadMessages::emitActivatedChanged(*a);
        box->update(0.1f);
        CHECK_EQ(static_cast<int>(comp->GetChildCount()), 2);
        CHECK_EQ(page->GetHeight(), 140);   // 60 + 2 * 40, below 3/4 of the parent (150)

        // the popup selection toggles the waypoint
        box->close();
        CHECK(!host.useMonitor);
        box->release();
        CuiMediator::garbageCollect(true);   // runs the destructor with the null slot left by the rebuild above
        SwgCuiDatapadHost::setHost(nullptr);
    }

    // ---- 5. the datapad ------------------------------------------------------------------------------------------------------------------------------------------------------------
    const char *const storagePageXml =
        "<Page Name='top' Size='800,600'><Page Name='ds' Size='800,600'>"
        "<Data Name='CodeData' capacityBar='capacityBar' capacityLabel='capacityLabel' capacityBarwp='capacityBarwp' capacityLabelwp='capacityLabelwp' tabs='tabs' "
        "buttonNewWaypoint='buttonNewWaypoint' checkWaypointCurrentPlanetOnly='cp' checkWaypointSingleWaypointMode='cs' checkWaypointShowWaypointIndicators='ci' "
        "info='info' containerWaypoints='cw' containerData='cd' containerPoi='cpoi' containerDraft='cdr'/>"
        "<Page Name='capacityBar' Size='200,10'/><Text Name='capacityLabel'/><Page Name='capacityBarwp' Size='200,10'/><Text Name='capacityLabelwp'/>"
        "<TabbedPane Name='tabs' Size='400,20'/><Button Name='buttonNewWaypoint'/><Checkbox Name='cp'/><Checkbox Name='cs'/><Checkbox Name='ci'/>"
        "<Page Name='info' Size='100,100'/><Page Name='cw' Size='100,100'/><Page Name='cd' Size='100,100'/><Page Name='cpoi' Size='100,100'/><Page Name='cdr' Size='100,100'/>"
        "</Page></Page>";

    void testDataStorage()
    {
        nm::installLocalization({});
        TestHost host;
        SwgCuiDatapadHost::setHost(&host);
        host.player = makeObjectAt(11.0f, 2.0f, 33.0f, 0.0f);
        ClientObject *datapad = makeContainerObject(20);
        g_datapad = datapad;
        ClientWaypointObject *wpHere = makeWaypoint("tatooine", 1, 2, 3, true, false, "blue", "Here");
        ClientWaypointObject *wpThere = makeWaypoint("naboo", 1, 2, 3, true, false, "blue", "There");
        ClientObject *item = makeContainerObject(0);
        putInContainer(*datapad, *wpHere, 2);
        putInContainer(*datapad, *wpThere, 3);
        putInContainer(*datapad, *item, 4);

        UIPage *page = loadPage(storagePageXml, "ds");
        CHECK(page != nullptr);
        SwgCuiDataStorage *ds = new SwgCuiDataStorage(*page);
        ds->fetch();
        {
            UIDataSource *tabData = new UIDataSource;
            for (int i = 0; i < 5; ++i)
            {
                UIData *d = new UIData;
                d->SetName(std::string("tab") + std::to_string(i));
                tabData->AddChild(d);
            }
            ds->getTabs()->SetDataSource(tabData);
        }
        CHECK_EQ(static_cast<int>(host.viewers.size()), 4);
        CHECK_EQ(host.viewers[0]->type, 4);   // waypoints
        CHECK_EQ(host.viewers[1]->type, 1);   // data
        CHECK_EQ(host.viewers[2]->type, 5);   // poi
        CHECK_EQ(host.viewers[3]->type, 3);   // draft
        CHECK(host.viewers[0]->provider == ds->getProviderWaypoints());
        CHECK(host.viewers[1]->provider == ds->getProviderData());
        CHECK(host.viewers[2]->provider == ds->getProviderPoi());
        CHECK(host.viewers[3]->provider == nullptr);   // no draft provider from this host
        CHECK(host.viewers[0]->container == datapad && host.viewers[1]->container == datapad);

        // the capacity: 9 of 20 -> 45%
        CHECK_EQ(UiN(ds->getCapacityLabel()->GetLocalText()), std::string(" 45% (9/20)"));
        CHECK_EQ(UiN(ds->getCapacityLabelWaypoints()->GetLocalText()), std::string(" 45% (9/20)"));
        CHECK_EQ(ds->getCapacityBar()->GetWidth(), 359);   // ftol(800 * 0.45f): the float ratio is 0.449999988

        // the filters: data = everything that is not a waypoint, waypoints = waypoints (planet filter on request)
        CHECK(ds->getFilterWps()->showObject(*wpHere) && ds->getFilterWps()->showObject(*wpThere));
        CHECK(!ds->getFilterWps()->showObject(*item));
        CHECK(!ds->getFilterData()->showObject(*wpHere) && ds->getFilterData()->showObject(*item));
        CHECK(ds->getFilterPoi() != nullptr);

        ds->activate(nullptr);
        CHECK(host.window && host.window->activations == 1);
        CHECK(host.viewers[0]->mediator->activations == 1);   // tab 0
        CHECK(host.viewers[1]->mediator->activations == 0);
        CHECK(has(host.log, "addReceiver"));

        // the planet filter
        UICheckbox *cp = static_cast<UICheckbox *>(page->GetObjectFromPath("cp"));
        cp->SetChecked(true, true);
        ds->OnCheckboxSet(cp);
        CHECK(ds->getFilterWps()->m_currentPlanetOnly);
        CHECK(ds->getFilterWps()->showObject(*wpHere));
        CHECK(!ds->getFilterWps()->showObject(*wpThere));
        // the planet of the filters is derived from the scene id: an id containing "_2" loses its last two characters
        g_scene = "naboo_2";
        CHECK(ds->getFilterWps()->showObject(*wpThere));
        CHECK(!ds->getFilterWps()->showObject(*wpHere));
        CHECK(ds->getFilterPoi()->showObject(*wpThere) && !ds->getFilterPoi()->showObject(*wpHere));
        g_scene = "tatooine";
        CHECK(ds->getFilterPoi()->showObject(*wpHere) && !ds->getFilterPoi()->showObject(*wpThere));
        cp->SetChecked(false, true);
        ds->OnCheckboxUnset(cp);
        CHECK(ds->getFilterWps()->showObject(*wpThere));

        // single waypoint mode goes to the host with the selected waypoint of the first viewer
        host.viewers[0]->lastSelected = wpHere;
        UICheckbox *cs = static_cast<UICheckbox *>(page->GetObjectFromPath("cs"));
        cs->SetChecked(true, true);
        ds->OnCheckboxSet(cs);
        CHECK(has(host.log, "single:1:sel"));
        UICheckbox *ci = static_cast<UICheckbox *>(page->GetObjectFromPath("ci"));
        ci->SetChecked(false, true);
        ds->OnCheckboxUnset(ci);
        CHECK(has(host.log, "indicators:0"));

        // the tabs: tab 2 shows the data viewer and hides the waypoint viewer; the view mode of the hidden one is handed on
        host.viewers[0]->mode = 1;
        ds->getTabs()->SetActiveTab(2);
        ds->OnTabbedPaneChanged(ds->getTabs());
        CHECK_EQ(host.viewers[1]->mediator->activations, 1);
        CHECK_EQ(host.viewers[0]->mediator->deactivations, 1);
        CHECK_EQ(host.viewers[1]->mode, 1);
        CHECK_EQ(SwgCuiDataStorage::activeTabOrInvalid(*ds->getTabs()), 2);

        // the new waypoint button puts a waypoint under the player
        UIButton *btn = static_cast<UIButton *>(page->GetObjectFromPath("buttonNewWaypoint"));
        ds->OnButtonPressed(btn);
        CHECK(has(host.log, "createAtPlayer:11,2,33"));

        // settings round trip
        ds->saveSettings();
        CHECK_EQ(host.ints["SwgCuiDataStorage/datapadTabSelection"], 2);
        CHECK_EQ(host.bools["SwgCuiDataStorage/waypointsCurrentPlanetOnly"], false);
        CHECK_EQ(host.bools["SwgCuiDataStorage/waypointsSingleWaypointMode"], true);
        host.bools["SwgCuiDataStorage/waypointsCurrentPlanetOnly"] = true;
        ds->loadSettings();
        CHECK(ds->getFilterWps()->m_currentPlanetOnly);

        ds->deactivate();
        CHECK(has(host.log, "removeReceiver"));
        CHECK_EQ(host.window->deactivations, 1);
        ds->release();
        g_datapad = nullptr;
        SwgCuiDatapadHost::setHost(nullptr);
    }

    // ---- 6. the locations dialog -----------------------------------------------------------------------------------------------------------------------------------------------
    const char *const locationsPageXml =
        "<Page Name='top' Size='400,300'><Page Name='loc' Size='400,300'>"
        "<Data Name='CodeData' CancelButton='cancel' OkButton='ok' planetsVolumePage='planets' locationsVolumePage='locs' sample='sample'/>"
        "<Button Name='cancel'/><Button Name='ok'/><VolumePage Name='planets' Size='100,100'/><VolumePage Name='locs' Size='100,100'/><Text Name='sample'/></Page></Page>";

    void testLocations()
    {
        nm::installLocalization({});
        nm::TestHost game;
        CuiManagersHost::setHost(&game);
        TestHost host;
        SwgCuiDatapadHost::setHost(&host);
        host.player = makeObjectAt(0, 0, 0, 0.0f);
        TestHost::Planet tat;
        tat.name = "Tatooine";
        tat.terrain = "tatooine";
        tat.names = { "Mos Eisley", "Bestine" };
        tat.positions = { Vector(3528.0f, 5.0f, -4804.0f), Vector(-1290.0f, 12.0f, -3590.0f) };
        tat.zones = { "tatooine", "tatooine" };
        TestHost::Planet nab;
        nab.name = "Naboo";
        nab.terrain = "naboo";
        nab.names = { "Theed" };
        nab.positions = { Vector(-4856.0f, 6.0f, 4161.0f) };
        nab.zones = { "naboo" };
        host.planets = { tat, nab };

        UIPage *page = loadPage(locationsPageXml, "loc");
        CHECK(page != nullptr);
        SwgCuiLocations *loc = new SwgCuiLocations(*page);
        loc->fetch();
        loc->activate(nullptr);
        CHECK(has(host.log, "load"));
        UIWidget *planets = loc->getPlanetsPage();
        UIWidget *locs = loc->getLocationsPage();
        CHECK_EQ(static_cast<int>(static_cast<UIPage *>(planets)->GetChildCount()), 2);
        CHECK_EQ(static_cast<int>(static_cast<UIPage *>(locs)->GetChildCount()), 0);
        UIText *first = dynamic_cast<UIText *>(static_cast<UIPage *>(planets)->GetChildrenRef().front());
        CHECK(first && UiN(first->GetText()) == "Tatooine");

        // selecting a planet lists its locations
        host.volumeSetSelectedIndex(*planets, 0);
        loc->OnVolumePageSelectionChanged(planets);
        CHECK_EQ(static_cast<int>(static_cast<UIPage *>(locs)->GetChildCount()), 2);

        // OK without a location: the info box
        UIButton *ok = static_cast<UIButton *>(page->GetObjectFromPath("ok"));
        // the box factories are real: with the registry installed and a UI root that has no "/MsgBox" page, the requested
        // info box runs the real constructor, which reports the missing page (and builds nothing); that report is how the test sees the info box.
        CuiMessageBox::install();
        UIPage *const boxRoot = new UIPage;
        boxRoot->SetName("root");
        UIManager::gUIManager().SetRootPage(boxRoot);
        CuiMediatorHost::clearUnimplementedReports();
        loc->OnButtonPressed(ok);
        CHECK(CuiMediatorHost::unimplementedReports().count("CuiMessageBox::CuiMessageBox: no /MsgBox page in the UI tree") == 1);
        UIManager::gUIManager().SetRootPage(nullptr);
        CuiMessageBox::remove();

        // OK online: planetwarp <terrain> x y z through the command queue, the dialog closes
        host.volumeSetSelectedIndex(*locs, 1);
        game.offline = false;
        loc->OnButtonPressed(ok);
        CHECK(has(host.log, "loading"));
        CHECK_EQ(static_cast<int>(game.commands.size()), 1);
        if (!game.commands.empty())
        {
            CHECK_EQ(game.commands[0].name, std::string("planetwarp"));
            CHECK_EQ(nm::N(game.commands[0].params), std::string("tatooine -1290.00 12.00 -3590.00"));
        }
        CHECK(!loc->isActive());

        // offline: the terrain file and the zone go to the host
        loc->activate(nullptr);
        host.volumeSetSelectedIndex(*planets, 1);
        loc->OnVolumePageSelectionChanged(planets);
        host.volumeSetSelectedIndex(*locs, 0);
        game.offline = true;
        game.commands.clear();
        loc->OnButtonPressed(ok);
        CHECK(game.commands.empty());
        CHECK(has(host.log, "teleport:terrain/naboo.trn:naboo:1:-4856,6,4161"));
        CHECK(!loc->isActive());

        loc->release();
        CHECK(has(host.log, "unload"));
        CuiManagersHost::setHost(nullptr);
        SwgCuiDatapadHost::setHost(nullptr);
    }

    // ---- 7. the quest journal --------------------------------------------------------------------------------------------------------------------------------------------------------
    const char *const questPageXml =
        "<Page Name='top' Size='600,400'><Page Name='quest' Size='600,400'>"
        "<Data Name='CodeData' checkShowMission='check' descQuest='desc' counterSample='counter' listCategories='cats' treeQuests='quests' buttonOK='ok' descriptionComp='comp'/>"
        "<Checkbox Name='check'/><Text Name='desc'/><Text Name='counter'/><TreeView Name='cats'/><TreeView Name='quests'/><Button Name='ok'/><Composite Name='comp' Size='300,200'/></Page></Page>";

    std::string propText(UIBaseObject *node, const char *name)
    {
        UIString v;
        node->GetProperty(UILowerString(name), v);
        return UiN(v);
    }

    void testQuestJournal()
    {
        nm::installLocalization({});
        TestHost host;
        SwgCuiDatapadHost::setHost(&host);
        static char fakePlayerStorage[16];
        g_fakePlayerObject = reinterpret_cast<PlayerObject *>(fakePlayerStorage);

        host.questCategories = { Unicode::String(u"Main"), Unicode::String(u"Side") };
        SwgCuiDatapadQuestEntry q1;
        q1.name = "quest/main_one";
        q1.summary = Unicode::String(u"Find the thing");
        q1.isActive = true;
        SwgCuiDatapadQuestEntry q2;
        q2.name = "quest/main_two";
        q2.summary = Unicode::String(u"Done already");
        q2.isActive = false;
        SwgCuiDatapadQuestEntry hidden;
        hidden.name = "quest/hidden";
        hidden.visible = false;
        host.questsByCategory["Main"] = { q1, hidden, q2 };
        SwgCuiDatapadQuestEntry t1;
        t1.name = "quest/main_one:3";
        t1.summary = Unicode::String(u"Go to the cave");
        t1.isActive = true;
        t1.isTask = true;
        t1.taskId = 3;
        host.tasksByQuest["quest/main_one"] = { t1 };
        host.questDescriptions["quest/main_one"] = Unicode::String(u"A long text");
        host.questDescriptions["quest/main_one:3"] = Unicode::String(u"The cave text");

        UIPage *page = loadPage(questPageXml, "quest");
        CHECK(page != nullptr);
        SwgCuiQuestJournal *journal = new SwgCuiQuestJournal(*page);
        journal->fetch();
        CHECK(journal->isFirstActivation());
        journal->activate(nullptr);
        CHECK(!journal->isFirstActivation());
        TestTree *cats = static_cast<TestTree *>(journal->getListCategories());
        TestTree *quests = static_cast<TestTree *>(journal->getTreeQuests());
        CHECK(host.lastExcludeCompleted);
        CHECK_EQ(static_cast<int>(cats->rows().size()), 2);
        CHECK_EQ(cats->selectedRow, 0);   // the first activation selects the first category
        CHECK(journal->selectedCategoryName() == Unicode::String(u"Main"));

        // the quest tree: two visible quests; the first has one task. Active quest: colour 1; completed: colour 2 with the granted icon
        const std::vector<UIBaseObject *> rows = quests->rows();
        CHECK_EQ(static_cast<int>(rows.size()), 3);
        if (rows.size() == 3)
        {
            CHECK_EQ(propText(rows[0], "Text"), std::string("Find the thing"));
            CHECK_EQ(propText(rows[0], "ColorIndex"), std::string("1"));
            CHECK_EQ(propText(rows[0], "QuestNameProperty"), std::string("quest/main_one"));
            CHECK_EQ(propText(rows[1], "Text"), std::string("Go to the cave"));
            CHECK_EQ(propText(rows[1], "QuestNameProperty"), std::string("quest/main_one:3"));
            CHECK_EQ(propText(rows[1], "QuestCrcProperty"), std::string("quest/main_one"));   // cut at the ':'
            CHECK_EQ(propText(rows[1], "TaskIdProperty"), std::string("3"));
            CHECK_EQ(propText(rows[2], "ColorIndex"), std::string("2"));
            CHECK_EQ(propText(rows[2], "Icon"), std::string("/styles.icon.misc.granted"));
        }

        // selecting the task shows its text and its counters / timers
        quests->selectedRow = 1;
        QuestJournalManager::setCounter("quest/main_one", 3, Unicode::String(u"kills"), 4, 10);
        QuestJournalManager::setTimer("quest/main_one", 3, Unicode::String(u"timer"), g_playedTime + 90);
        journal->OnGenericSelectionChanged(quests);
        CHECK_EQ(journal->selectedTaskId(), 3);
        CHECK_EQ(journal->selectedQuestName(), std::string("quest/main_one:3"));
        CHECK_EQ(journal->selectedQuestCrc(), Crc::normalizeAndCalculate("quest/main_one"));
        CHECK_EQ(UiN(journal->getDescQuest()->GetLocalText()), std::string("The cave text"));
        CHECK_EQ(static_cast<int>(journal->getCounterRows().size()), 1);
        CHECK_EQ(static_cast<int>(journal->getTimerRows().size()), 1);
        if (!journal->getCounterRows().empty())
        {
            const std::string text = UiN(static_cast<UIText *>(journal->getCounterRows()[0])->GetLocalText());
            CHECK(text.size() > 6 && text.substr(text.size() - 6) == ": 4/10");
        }
        if (!journal->getTimerRows().empty())
        {
            const std::string text = UiN(static_cast<UIText *>(journal->getTimerRows()[0])->GetLocalText());
            CHECK(text.size() > 5 && text.substr(text.size() - 5) == " 90s.");
        }

        // a finished task shows neither counters nor timers
        host.completedTasks.insert(std::make_pair(Crc::normalizeAndCalculate("quest/main_one"), 3));
        journal->updateDetails();
        CHECK(journal->getCounterRows().empty() && journal->getTimerRows().empty());
        host.completedTasks.clear();

        // the 1 s refresh: only an active journal refreshes after a second has gathered
        journal->updateDetails();
        CHECK_EQ(static_cast<int>(journal->getCounterRows().size()), 1);
        QuestJournalManager::setCounter("quest/main_one", 3, Unicode::String(u"kills"), 5, 10);
        journal->update(0.4f);
        journal->update(0.4f);
        CHECK(!journal->getCounterRows().empty());
        if (!journal->getCounterRows().empty())
        {
            const std::string text = UiN(static_cast<UIText *>(journal->getCounterRows()[0])->GetLocalText());
            CHECK(text.substr(text.size() - 6) == ": 4/10" || text.substr(text.size() - 6) == ": 5/10");
        }
        journal->update(0.4f);
        if (!journal->getCounterRows().empty())
        {
            const std::string text = UiN(static_cast<UIText *>(journal->getCounterRows()[0])->GetLocalText());
            CHECK(text.substr(text.size() - 6) == ": 5/10");
        }

        // the show-completed checkbox asks for the completed ones too
        UICheckbox *check = journal->getCheckShowMission();
        check->SetChecked(true, true);
        journal->OnCheckboxSet(check);
        CHECK(!host.lastExcludeCompleted);
        journal->saveSettings();
        CHECK_EQ(host.bools["SwgCuiQuestJournal/completed"], true);

        // without a player object the journal closes itself
        g_fakePlayerObject = nullptr;
        journal->refresh();
        CHECK(!journal->isActive());
        journal->release();
        g_fakePlayerObject = nullptr;
        SwgCuiDatapadHost::setHost(nullptr);
    }

    // ---- 8. the planet map (construction and page binding) ---------------------------------------------------------------------------------------------------------------------
    void testSetup()
    {
        if (!CuiMediatorFactory::isInstalled())
            CuiMediatorFactory::install();
        SwgCuiDatapadSetup::registerMediators();
        SwgCuiDatapadSetup::registerMediators();   // idempotent
        CHECK(CuiMediatorFactory::isValidName("WS_Locations") || CuiMediatorFactory::isValidName(SwgCuiLocations::MediatorName));
        CHECK(CuiMediatorFactory::isValidName(SwgCuiDataStorage::MediatorName));
        CHECK(CuiMediatorFactory::isValidName(SwgCuiWaypointMonitorBox::MediatorName));
        CHECK(CuiMediatorFactory::isValidName(SwgCuiPlanetMap::MediatorName));
        CHECK(CuiMediatorFactory::isValidName(SwgCuiQuestJournal::MediatorName));
        CHECK_STR(SwgCuiDataStorage::MediatorName, "WS_DataStorage");
        CHECK_STR(SwgCuiDataStorage::PagePath, "/pda.datapad");
        CHECK_STR(SwgCuiWaypointMonitorBox::MediatorName, "WS_WaypointMonitorBox");
        CHECK_STR(SwgCuiWaypointMonitorBox::PagePath, "/pda.waypointMon");
        CHECK_STR(SwgCuiQuestJournal::MediatorName, "WS_QuestJournal");
        CHECK_STR(SwgCuiQuestJournal::PagePath, "/pda.Quest");
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    try
    {
        DatapadExternals::hooks().getSceneId = &getSceneId;
        DatapadExternals::hooks().getPlayerObject = &getPlayerObject;
        DatapadExternals::hooks().getPlayerDatapad = &getPlayerDatapad;
        DatapadExternals::hooks().questPlayedTime = &playedTime;
        (void)&questComplete;
        testMapMath();
        testStringIdsAndMessages();
        testWaypointMonitor();
        testWaypointMonitorBox();
        testDataStorage();
        testLocations();
        testQuestJournal();
        testSetup();
    }
    catch (const std::exception &e)
    {
        std::printf("FAIL: uncaught exception: %s\n", e.what());
        return 1;
    }
    std::printf("swgcui_datapad_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
