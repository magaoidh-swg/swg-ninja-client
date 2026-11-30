// hud_radial_unit_test -- behaviour of CuiMenuInfoHelper and the CuiRadialMenuManager menu cache (request / response / timeout handling).
// Every expected value is derived by hand from the behaviour of the original client.  populateMenu and the selection flow are tested by
// hud_menu_unit_test.
#include "TestHarness.h"
#include "HudTestSupport.h"

#include "PerThreadData.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIDataSourceContainer.h"
#include "UIPopupMenu.h"
#include "UIRadialMenu.h"
#include "UIWidget.h"

using namespace CuiTest;
using Cui::MenuInfoTypes::Type;

namespace
{
    // ---------------------------------------------------------------------------------------------------------------------------------------------------
    void testHelper()
    {
        std::printf("-- CuiMenuInfoHelper: items, labels, ranges, data sources\n");
        CuiMenuInfoHelper::resetServices();
        CuiMenuInfoHelper::services().getLocalizedLabel = [](int type, int got) { return W(("L" + std::to_string(type) + "/" + std::to_string(got)).c_str()); };
        CuiMenuInfoHelper h;
        CHECK_EQ(h.getNextItemId(), 1);
        CHECK_EQ(h.addRootMenu(Cui::MenuInfoTypes::EXAMINE, 5), 1);          // addMenuInternal: ids count from 1
        CHECK_EQ(h.addRootMenu(Cui::MenuInfoTypes::EXAMINE, 5), 0);          // a type is added once
        CHECK_EQ(h.addRootMenu(Cui::MenuInfoTypes::UNKNOWN, 5), 0);          // UNKNOWN never
        CHECK_EQ(h.addSubMenu(99, Cui::MenuInfoTypes::ITEM_DROP, 5), 0);     // unknown parent
        const int loot = h.addRootMenu(Cui::MenuInfoTypes::LOOT_ALL, 5, true);
        CHECK_EQ(loot, 2);
        CHECK_EQ(h.addSubMenu(loot, Cui::MenuInfoTypes::LOOT, 5), 3);
        CHECK_EQ(h.addSubMenu(loot, Cui::MenuInfoTypes::CONVERSE_RESPONSE, "a"), 4);
        CHECK_EQ(h.addSubMenu(loot, Cui::MenuInfoTypes::CONVERSE_RESPONSE, "b"), 5);       // CONVERSE_RESPONSE may repeat
        CHECK_EQ(h.addRootMenu(Cui::MenuInfoTypes::ITEM_DESTROY, W("Del"), false), 6);
        CHECK_EQ(h.getNextItemId(), 7);
        CHECK_EQ(describeVector(h.getDataVector()), "1.0/7:01 2.0/36:03 3.2/35:01 4.2/27:01 5.2/27:01 6.0/14:01");
        CHECK(N(h.getDataVector()[0].m_label) == "L7/5");
        CHECK(h.getDefault() == &h.getDataVector().front());
        CHECK(h.findDataByType(36) == &h.getDataVector()[1] && h.findDataByType(99) == nullptr);
        h.purgeLabels();
        CHECK(h.getDataVector()[0].m_label.empty() && h.getDataVector()[5].m_label.empty());

        // copy / assign / vector constructor: the vector constructor restarts the id counter, copy and assignment keep it
        CuiMenuInfoHelper copy(h);
        CHECK_EQ(copy.getNextItemId(), 7);
        CuiMenuInfoHelper fromVector(h.getDataVector());
        CHECK_EQ(fromVector.getNextItemId(), 1);
        CuiMenuInfoHelper assigned;
        assigned = h;
        CHECK_EQ(assigned.getNextItemId(), 7);
        CHECK_EQ(assigned.getDataVector().size(), h.getDataVector().size());
        h.clear();
        CHECK(h.getDataVector().empty() && h.getNextItemId() == 1 && h.getDefault() == nullptr);

        // makeLabels
        UIString actual, label;
        CuiMenuInfoHelper::makeLabels(item(1, 0, 7), actual, label, 9, -1);
        CHECK(N(actual) == "L7/9" && N(label) == "L7/9");
        actual.clear();
        label.clear();
        CuiMenuInfoHelper::makeLabels(item(1, 0, 7), actual, label, 9, 3);
        CHECK(N(actual) == "L7/9" && N(label) == "3) L7/9");                 // "%d) " numbering of root items
        actual.clear();
        label.clear();
        CuiMenuInfoHelper::makeLabels(item(1, 0, 0x43), actual, label, 9, 3);
        CHECK(actual.empty() && label.empty());                               // server menus keep the label the server sent
        CuiMenuInfoHelper::services().decodeString = [](const UIString &s) { return W("<") + s + W(">"); };
        CuiMenuInfoHelper::makeLabels(item(1, 0, 0x50, 1, "Hi"), actual, label, 9, -1);
        CHECK(N(actual) == "<Hi>" && N(label) == "<Hi>");

        // updateRanges
        CuiMenuInfoHelper rh;
        rh.addRootMenu(Cui::MenuInfoTypes::EXAMINE, 0);
        rh.addRootMenu(Cui::MenuInfoTypes::ITEM_PICKUP, 0);
        rh.addRootMenu(Cui::MenuInfoTypes::COMBAT_ATTACK, 0);
        CuiMenuInfoHelper::services().getRangeForMenuType = [](int type, float &range) {
            if (type == 7)
                range = 100.0f;
            else if (type == 10)
                range = 8.0f;
            else
                return false;
            return true;
        };
        Object *far1 = new Object();
        Object *near1 = new Object();
        near1->addToWorld();
        CHECK(!far1->isInWorld() && near1->isInWorld());
        CHECK(rh.updateRanges(5.0f, *near1) == false);                        // everything in range, nothing was out of range
        CHECK(rh.updateRanges(20.0f, *near1));                                // PICKUP (limit 8) is out of range now; the in-range EXAMINE and the unlimited ATTACK stay
        CHECK(!rh.getDataVector()[0].isOutOfRange() && rh.getDataVector()[1].isOutOfRange() && !rh.getDataVector()[2].isOutOfRange());
        CHECK(!rh.updateRanges(20.0f, *near1));                               // nothing changed since the last call
        CHECK(rh.updateRanges(5.0f, *near1));                                 // back in range: flag cleared, reported
        CHECK(!rh.getDataVector()[1].isOutOfRange());
        CHECK(rh.updateRanges(20.0f, *far1));                                 // an object that is not in the world is not flagged, but the call still reports a change
        CHECK(!rh.getDataVector()[1].isOutOfRange());
        delete far1;
        delete near1;
        CuiMenuInfoHelper::resetServices();

        // updateRadialMenu: one UIData per root item, sub menus in the popup data source containers
        CuiMenuInfoHelper::services().getLocalizedLabel = [](int type, int) { return W(("T" + std::to_string(type)).c_str()); };
        CuiMenuInfoHelper rm;
        const int examine = rm.addRootMenu(Cui::MenuInfoTypes::EXAMINE, 0);
        const int converse = rm.addRootMenu(Cui::MenuInfoTypes::CONVERSE_RESPOND, W("Talk"), true);
        rm.addSubMenu(converse, Cui::MenuInfoTypes::CONVERSE_RESPONSE, "Hello");
        rm.addSubMenu(converse, Cui::MenuInfoTypes::CONVERSE_RESPONSE, "Bye");
        const int open = rm.addRootMenu(Cui::MenuInfoTypes::ITEM_OPEN, 0);
        rm.addSubMenu(open, Cui::MenuInfoTypes::ITEM_OPEN_NEW_WINDOW, 0);
        (void)examine;
        rm.getDataVector()[0].setOutOfRange(true);
        UIRadialMenu *radial = new UIRadialMenu;
        radial->Attach(nullptr);
        rm.updateRadialMenu(*radial, 0);
        UIDataSource *ds = radial->GetDataSource();
        CHECK(ds != nullptr && ds->GetName() == "CuiMenuInfoHelperDataSource");
        CHECK_EQ(ds->GetChildCount(), 3ul);
        UIData *d7 = static_cast<UIData *>(ds->GetChild("7"));
        UIData *d26 = static_cast<UIData *>(ds->GetChild("26"));
        UIData *d16 = static_cast<UIData *>(ds->GetChild("16"));
        CHECK(d7 && d26 && d16);
        UIString text;
        CHECK(d7->GetProperty(UIPopupMenu::DataProperties::Text, text) && N(text) == "1) T7");
        CHECK(d7->GetProperty(CuiMenuInfoHelper::DataProperties::ActualLabel, text) && N(text) == "T7");
        CHECK(d26->GetProperty(UIPopupMenu::DataProperties::Text, text) && N(text) == "2) Talk");
        CHECK(d16->GetProperty(UIPopupMenu::DataProperties::Text, text) && N(text) == "3) T16");
        int rootIndex = 0;
        CHECK(d16->GetPropertyInteger(CuiMenuInfoHelper::PROP_ROOT_INDEX, rootIndex) && rootIndex == 3);
        bool flag = false;
        float opacity = 0.0f;
        CHECK(d7->GetPropertyBoolean(UIWidget::PropertyName::Enabled, flag) && flag);
        CHECK(d7->GetPropertyBoolean(CuiMenuInfoHelper::PROP_SERVER_NOTIFY, flag) && !flag);
        CHECK(d26->GetPropertyBoolean(CuiMenuInfoHelper::PROP_SERVER_NOTIFY, flag) && flag);
        CHECK(d7->GetPropertyFloat(UIWidget::PropertyName::Opacity, opacity) && opacity == 0.5f);    // out of range
        CHECK(d16->GetPropertyFloat(UIWidget::PropertyName::Opacity, opacity) && opacity == 1.0f);
        UIDataSourceContainer *talk = radial->GetPopupDataSourceContainer(std::string("26"), false);
        CHECK(talk != nullptr);
        CHECK_EQ(talk->GetChildCount(), 2ul);
        CHECK(talk->GetChild("27 0") != nullptr && talk->GetChild("27 1") != nullptr);       // CONVERSE_RESPONSE children are numbered "%d %d"
        UIDataSourceContainer *openMenu = radial->GetPopupDataSourceContainer(std::string("16"), false);
        CHECK(openMenu != nullptr && openMenu->GetChild("17") != nullptr);
        // a second pass keeps the root index of existing entries and refreshes the rest; the conversation container is rebuilt
        rm.getDataVector()[0].setOutOfRange(false);
        rm.updateRadialMenu(*radial, 0);
        CHECK(d7->GetPropertyFloat(UIWidget::PropertyName::Opacity, opacity) && opacity == 1.0f);
        CHECK_EQ(talk->GetChildCount(), 2ul);
        // the server may not change the conversation menu: without a label the container is left alone
        rm.getDataVector()[1].m_label.clear();
        talk->AddChild(new UIDataSource);
        const unsigned long before = talk->GetChildCount();
        rm.updateRadialMenu(*radial, 0);
        CHECK_EQ(talk->GetChildCount(), before);
        radial->Detach(nullptr);

        // updatePopupMenu
        UIPage *owner = loadPage("<Page Name='o'/>", nullptr);
        UIPopupMenu *popup = new UIPopupMenu(owner);
        popup->Attach(nullptr);
        rm.updatePopupMenu(*popup, 0);
        UIDataSourceContainer *dsc = popup->GetDataSourceContainer();
        CHECK(dsc != nullptr && dsc->GetName() == "CuiMenuInfoHelperDataSourceContainer");
        CHECK(dsc->GetChild("7") != nullptr && dsc->GetChild("26") != nullptr && dsc->GetChild("16") != nullptr);
        UIDataSource *p26 = static_cast<UIDataSource *>(dsc->GetChild("26"));
        std::string sub;
        CHECK(p26->GetPropertyNarrow(UIPopupMenu::DataProperties::SubMenu, sub) && sub == "26_subMenu");
        UIDataSourceContainer *subContainer = static_cast<UIDataSourceContainer *>(dsc->GetChild("26_subMenu"));
        CHECK(subContainer != nullptr && subContainer->GetChild("26") != nullptr && subContainer->GetChild("27") != nullptr);   // putSelf adds the parent entry first
        // the sub menu containers are moved to the bottom of the container
        UIBaseObject::UIObjectList kids;
        dsc->GetChildren(kids);
        CHECK(kids.size() == 5 && kids.back()->GetName() == "16_subMenu" && kids.front()->GetName() != "26_subMenu");
        popup->Detach(nullptr);
        CuiMenuInfoHelper::resetServices();
    }
}

namespace
{
    // ---------------------------------------------------------------------------------------------------------------------------------------------------
    void testCache()
    {
        std::printf("-- CuiRadialMenuManager: menu cache and requests\n");
        Env env;
        freshManager(env);
        env.playerObject = makeObject(env, 1);
        env.player.exists = true;
        Object *target = makeObject(env, 1000);
        Facts tf;
        tf.isClientObject = tf.hasTangible = true;
        tf.count = 5;
        tf.condition = 3;
        env.facts[1000] = tf;
        const NetworkId id(1000);
        const DataVector clientData(1, item(1, 0, 7));
        DataVector combined;
        uint8_t sequence = 99;

        // 1: no entry -> request
        CHECK(!CRM::findOrRequestCache(id, clientData, 30.0f, combined, sequence));
        CHECK_EQ(sequence, 0);                                                // the global sequence
        CHECK_EQ(env.requests.size(), static_cast<size_t>(1));
        CHECK(env.requests[0].target == id && env.requests[0].requestor == NetworkId(1) && env.requests[0].sequence == 0);
        CHECK_EQ(describeVector(env.requests[0].data), "1.0/7:01");
        const CRM::CacheData *cd = CRM::findCache(id);
        CHECK(cd && !cd->ok && cd->responsePending && cd->lastCounter == 5 && cd->lastCondition == 3 && cd->timestamp == 0.0f);
        CHECK_EQ(CRM::pendingResponses().size(), static_cast<size_t>(1));
        CHECK(CRM::pendingResponses()[0].networkId == id && CRM::pendingResponses()[0].timestamp == 100.0f);

        // 2: still waiting -> no second request, the pending sequence is reported
        env.now = 101.0f;
        sequence = 77;
        CHECK(!CRM::findOrRequestCache(id, clientData, 30.0f, combined, sequence));
        CHECK_EQ(sequence, 0);
        CHECK_EQ(env.requests.size(), static_cast<size_t>(1));

        // 3: the answer.  Duplicate types collapse to the LAST entry; order of first appearance is kept
        DataVector answer;
        answer.push_back(item(1, 0, 7, 3));
        answer.push_back(item(2, 0, 14, 3));
        answer.push_back(item(3, 0, 7, 1, "again"));
        CRM::updateCache(id, 0, answer);
        cd = CRM::findCache(id);
        CHECK(cd->ok && !cd->responsePending && cd->timestamp == 101.0f);
        CHECK_EQ(describeVector(cd->combinedData), "3.0/7:01 2.0/14:03");
        CHECK(N(cd->combinedData[0].m_label) == "again");

        // 4: fresh within 2 seconds: cached
        env.now = 102.0f;
        CHECK(CRM::findOrRequestCache(id, clientData, 30.0f, combined, sequence));
        CHECK_EQ(describeVector(combined), "3.0/7:01 2.0/14:03");
        CHECK_EQ(env.requests.size(), static_cast<size_t>(1));

        // 5: older than 2 seconds: cached AND refreshed in the background
        env.now = 104.0f;
        combined.clear();
        CHECK(CRM::findOrRequestCache(id, clientData, 30.0f, combined, sequence));
        CHECK_EQ(describeVector(combined), "3.0/7:01 2.0/14:03");
        CHECK_EQ(env.requests.size(), static_cast<size_t>(2));
        cd = CRM::findCache(id);
        CHECK(cd->ok && cd->responsePending);
        // 6: refresh pending: just the cache
        env.now = 105.0f;
        CHECK(CRM::findOrRequestCache(id, clientData, 30.0f, combined, sequence));
        CHECK_EQ(env.requests.size(), static_cast<size_t>(2));

        // 7: the object changed (count 5 -> 0): the cached menu is invalid
        Facts changed = tf;
        changed.count = 0;
        CRM::updateCache(id, 0, answer);                                      // the answer is cached with the object as it is now (count 5)
        env.facts[1000] = changed;
        env.now = 106.0f;
        CHECK(!CRM::findOrRequestCache(id, clientData, 30.0f, combined, sequence));
        CHECK_EQ(env.requests.size(), static_cast<size_t>(3));
        cd = CRM::findCache(id);
        CHECK(!cd->ok && cd->responsePending && cd->lastCounter == 0);
        env.facts[1000] = tf;

        // 8: stale answers (sequence smaller than the pending one) are dropped with a warning
        FoundationDebug::resetWarningCount();
        // advance the global sequence the way createMenu does: touching the cache of another object increments it
        env.facts[2000] = tf;
        makeObject(env, 2000);
        for (int i = 0; i < 4; ++i)
            CRM::touchCache(NetworkId(2000));
        CHECK_EQ(CRM::getSequenceGlobal(), 4);
        env.now = 107.0f;
        CRM::updateCache(id, 0, answer);                                      // accepted (cd.sequence is 0)
        CHECK(CRM::findCache(id)->ok);
        env.now = 150.0f;                                                     // expired: asks again and tags the request with sequence 4
        CHECK(!CRM::findOrRequestCache(id, clientData, 30.0f, combined, sequence));
        CHECK_EQ(CRM::findCache(id)->sequence, 4);
        const size_t requestsSoFar = env.requests.size();
        CRM::updateCache(id, 3, answer);
        CHECK_EQ(FoundationDebug::getWarningCount(), 1);
        CHECK(!CRM::findCache(id)->ok);
        CRM::updateCache(id, 4, answer);
        CHECK(CRM::findCache(id)->ok && FoundationDebug::getWarningCount() == 1);
        CRM::updateCache(NetworkId(31337), 1, answer);                        // no entry at all
        CHECK_EQ(FoundationDebug::getWarningCount(), 2);

        // 9: different client data replaces the cached client data and asks again
        DataVector other(1, item(1, 0, 11));
        env.now = 151.0f;
        CHECK(!CRM::findOrRequestCache(id, other, 30.0f, combined, sequence));
        CHECK_EQ(describeVector(CRM::findCache(id)->clientData), "1.0/11:01");
        CHECK(env.requests.size() == requestsSoFar + 1);

        // 10: invalid / waypoint ids and unmanipulable objects need no server
        combined.clear();
        CHECK(CRM::findOrRequestCache(NetworkId(), clientData, 30.0f, combined, sequence));
        CHECK_EQ(describeVector(combined), "1.0/7:01");
        env.waypointIds[777] = true;
        combined.clear();
        CHECK(CRM::findOrRequestCache(NetworkId(777), clientData, 30.0f, combined, sequence));
        CHECK_EQ(describeVector(combined), "1.0/7:01");
        static bool allow = false;
        CRM::registerCanBeManipulated([](const Object *) { return allow; });
        CRM::registerCanBeManipulated([](const Object *) { return true; });
        combined.clear();
        const size_t beforeRequests = env.requests.size();
        CHECK(CRM::findOrRequestCache(id, clientData, 30.0f, combined, sequence));      // true without touching `combined`
        CHECK(combined.empty() && env.requests.size() == beforeRequests);
        CHECK(!CRM::canBeManipulated(target));
        allow = true;
        CHECK(CRM::canBeManipulated(target));

        // 11: fake network ids are answered by the client
        env.fakeIds[4000] = true;
        makeObject(env, 4000);
        env.facts[4000] = tf;
        const size_t beforeFake = env.requests.size();
        CHECK(!CRM::findOrRequestCache(NetworkId(4000), clientData, 30.0f, combined, sequence));
        CHECK(env.requests.size() == beforeFake);
        CHECK(CRM::findCache(NetworkId(4000))->ok && describeVector(CRM::findCache(NetworkId(4000))->combinedData) == "1.0/7:01");

        // 12: single player answers locally with the "server test" item (id 250, type 0x44, enabled + server notify)
        env.single = true;
        makeObject(env, 5000);
        env.facts[5000] = tf;
        CHECK(!CRM::findOrRequestCache(NetworkId(5000), clientData, 30.0f, combined, sequence));
        CHECK(CRM::findCache(NetworkId(5000))->ok);
        CHECK_EQ(describeVector(CRM::findCache(NetworkId(5000))->combinedData), "1.0/7:01 250.0/68:03");
        CHECK(N(CRM::findCache(NetworkId(5000))->combinedData[1].m_label) == "server test");
        env.single = false;
    }

    void testUpdateAndMessages()
    {
        std::printf("-- CuiRadialMenuManager: update timeouts and server answers\n");
        Env env;
        freshManager(env);
        env.playerObject = makeObject(env, 1);
        env.player.exists = true;
        Object *target = makeObject(env, 1000);
        Facts tf;
        tf.isClientObject = tf.hasTangible = true;
        env.facts[1000] = tf;
        const NetworkId id(1000);
        const DataVector clientData(1, item(1, 0, 7));
        DataVector combined;
        uint8_t sequence = 0;
        CHECK(!CRM::findOrRequestCache(id, clientData, 30.0f, combined, sequence));
        CHECK_EQ(env.requests.size(), static_cast<size_t>(1));

        // before the 5 second timeout nothing happens; the frame time accumulates for the double click debounce
        env.now = 104.9f;
        CRM::update();
        CHECK_EQ(env.requests.size(), static_cast<size_t>(1));
        CHECK_EQ(CRM::pendingResponses().size(), static_cast<size_t>(1));
        // at 5 s with the answer still pending the request is sent again (warning) and the entry's timestamp moves
        FoundationDebug::resetWarningCount();
        env.now = 105.0f;
        CRM::update();
        CHECK_EQ(env.requests.size(), static_cast<size_t>(2));
        CHECK(env.requests[1].target == id && env.requests[1].sequence == 0 && describeVector(env.requests[1].data) == "1.0/7:01");
        CHECK_EQ(FoundationDebug::getWarningCount(), 1);
        CHECK(CRM::pendingResponses()[0].timestamp == 105.0f);
        // the answer arrives: the entry is dropped at the next timeout without a resend
        ObjectMenuData response(ControllerMessageId::ObjectMenuResponse);
        response.target = 1000;
        response.requestor = 1;
        response.sequence = 0;
        RadialMenuEntry e;
        e.id = 1;
        e.parent = 0;
        e.radialType = 7;
        e.flags = 3;
        response.entries.push_back(e);
        CRM::handleObjectMenuRequestMessage(response);
        CHECK(CRM::findCache(id)->ok);
        env.now = 110.0f;
        CRM::update();
        CHECK_EQ(env.requests.size(), static_cast<size_t>(2));
        CHECK(CRM::pendingResponses().empty());
        // a timed out entry for an object that is gone is dropped without a request
        makeObject(env, 1001);
        env.facts[1001] = tf;
        CRM::findOrRequestCache(NetworkId(1001), clientData, 30.0f, combined, sequence);
        env.now = 116.0f;
        NetworkIdManager::removeObject(*NetworkIdManager::getObjectById(NetworkId(1001)));
        CRM::update();
        CHECK(CRM::pendingResponses().empty() && env.requests.size() == 3);
        // no player: everything pending is forgotten
        CRM::findOrRequestCache(id, DataVector(1, item(1, 0, 11)), 30.0f, combined, sequence);
        CHECK(!CRM::pendingResponses().empty());
        env.playerObject = nullptr;
        CRM::update();
        CHECK(CRM::pendingResponses().empty());
        // no controller: the request cannot be resent and the entry is dropped
        env.playerObject = makeObject(env, 2);
        env.controller = false;
        const size_t sent = env.requests.size();
        CRM::findOrRequestCache(id, clientData, 30.0f, combined, sequence);
        env.now = 130.0f;
        CRM::update();
        CHECK(env.requests.size() == sent && CRM::pendingResponses().empty());
        env.controller = true;

        // answers that complete a pending "wait for the server" selection
        CRM::waitForServerNotifyState(7, id, 9);
        CHECK_EQ(CRM::getPendingServerNotifications().size(), static_cast<size_t>(1));
        response.sequence = 3;                                                // another sequence: stays pending, nothing is sent
        CRM::handleObjectMenuRequestMessage(response);
        CHECK(env.selects.empty() && CRM::getPendingServerNotifications().size() == 1);
        response.sequence = 9;
        CRM::updateCache(id, 0, DataVector());                                // keep the cache entry valid for sequence 9
        CRM::handleObjectMenuRequestMessage(response);
        CHECK(env.selects.size() == 1 && env.selects[0].first == id && env.selects[0].second == 7);
        CHECK(CRM::getPendingServerNotifications().empty());
        (void)target;
    }
}


int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    PerThreadData::install();
    try
    {
        testHelper();
        testCache();
        testUpdateAndMessages();
    }
    catch (const std::exception &e)
    {
        std::printf("EXCEPTION: %s\n", e.what());
        return 1;
    }
    std::printf("hud_radial_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
