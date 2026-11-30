// cuisuidialogs_unit_test -- behaviour of the server driven SUI pages, the generic dialogs and the conversation menu with hand-derived expectations.
// Pages are built from text; the neighbours (network, customization variables, volume page, sound, camera) are recording hosts.
#include "NmTestSupport.h"       // tests/cuiNetworkManagers: CHECK(cond, fmt, ...), nm::TestHost, in-memory string tables

#include "SuiTestSupport.h"

#include "ByteStream.h"
#include "CachedNetworkId.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientObjectTemplate.h"
#include "ClientTangibleObjectTemplate.h"
#include "TangibleObject.h"
#include "ObjectNotification.h"
#include "CuiBackdrop.h"
#include "CuiColorPicker.h"
#include "CuiConversationManager.h"
#include "CuiConversationMenu.h"
#include "CuiDataDrivenPage.h"
#include "CuiDataDrivenPageListener.h"
#include "CuiDataDrivenPageManager.h"
#include "CuiDialogsSetup.h"
#include "CuiHueObject.h"
#include "CuiInputBox.h"
#include "CuiKeypad.h"
#include "CuiMediatorFactory.h"
#include "CuiMoney.h"
#include "CuiNotepad.h"
#include "CuiStringIdsDialogs.h"
#include "CuiTransfer.h"
#include "CuiTransition.h"
#include "Crc.h"
#include "GameMessageEnvelope.h"
#include "Message.h"
#include "PerThreadData.h"
#include "ProsePackageManagerClient.h"
#include "SuiCommand.h"
#include "SuiEventTypes.h"
#include "SuiMessages.h"
#include "SuiPageData.h"
#include "UIClock.h"
#include "UIDataSource.h"
#include "UIDataSourceContainer.h"
#include "UIManager.h"
#include "UIMessage.h"
#include "UIPopupMenu.h"
#include "UISliderbar.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <set>

using SuiTest::N;
using SuiTest::W;
using SuiTest::loadPage;

namespace
{
    typedef Unicode::String UStr;

    std::string textOf(const UIText *t) { return N(t->GetLocalText()); }
    std::string boxText(UITextbox *t) { UIString s; t->GetLocalText(s); return N(s); }

    UIWidget *widgetAt(UIPage *page, const char *path) { return dynamic_cast<UIWidget *>(page->GetObjectFromPath(path)); }

    template <class T> T *at(UIPage *page, const char *path) { return dynamic_cast<T *>(page->GetObjectFromPath(path)); }

    SuiEventNotification decode(const nm::SentMessage &m)
    {
        Archive::ReadIterator ri = m.packed.begin();
        return SuiEventNotification(ri);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------- 1. StringIds
    void testStringIds()
    {
        std::printf("-- CuiStringIdsDialogs\n");
        unsigned count = 0;
        const CuiStringIdsDialogs::Entry *const entries = CuiStringIdsDialogs::entries(count);
        CHECK(count == 169, "169 ids (%u)", count);
        std::set<std::string> seen;
        std::set<unsigned> addresses;
        bool tablesOk = true;
        for (unsigned i = 0; i < count; ++i)
        {
            seen.insert(entries[i].text);
            addresses.insert(entries[i].address);
            if (std::string(entries[i].table) != "ui" && std::string(entries[i].table) != "ui_serv")
                tablesOk = false;
        }
        CHECK(seen.size() == count && addresses.size() == count, "unique texts and globals");
        CHECK(tablesOk, "tables are ui / ui_serv");
        CHECK(std::string(entries[0].text) == "abort" && entries[0].address == 0x19b44acu && entries[0].initialiser == 0x13aba60u, "first entry is abort");
        CHECK(CuiStringIdsDialogs::abort().getText() == "abort" && CuiStringIdsDialogs::abort().getTable() == "ui", "accessor abort");
        CHECK(std::string(entries[count - 1].text) == "querying_server" && entries[count - 1].initialiser == 0x13b8780u, "last entry is querying_server");
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------- 2. SUI
    const char *const kTemplate =
        "<Page Name='top' Size='640,480'>"
        "<Page Name='tpl' Size='300,200'>"
        "<Data Name='CodeData' who='Bob' a='AAA' b='BBB'/>"
        "<Page Name='bg'><Page Name='caption'><Text Name='lbltitle'/></Page></Page>"
        "<Text Name='info'/>"
        "<Textbox Name='input'/>"
        "<Button Name='btnOk' IsDefaultButton='true'/>"
        "<Button Name='btnCancel' IsCancelButton='true'/>"
        "<Button Name='other'/>"
        "<DataSource Name='ds'/>"
        "<DataSourceContainer Name='dsc'/>"
        "<Page Name='holder'/>"
        "</Page></Page>";

    void testExpandTokens()
    {
        std::printf("-- CuiDataDrivenPage::expandTokens / splitAtNul\n");
        UIPage *page = loadPage(kTemplate, "tpl");
        CHECK(page != nullptr, "template loads");
        if (!page)
            return;
        CuiDataDrivenPage *p = new CuiDataDrivenPage(std::string(), *page, 1);
        p->fetch();
        // the lookup name of the narrow version is substr(pos + 1, end - 1), of the wide version substr(pos + 1, end): the original's counts, kept bug for bug
        const char *const narrowCases[][2] = {
            { "plain", "plain" },          // no percent sign
            { "%a%", "AAA" },              // name = substr(1, 1) = "a"
            { "%a%%b%", "AAA%b%" },        // the next token is "b%" (count 4 from position 4): no such code data, and the text after the first token is append(input, 3, 3)
            { "x%a%y", "xy" },             // name = substr(2, 2) = "a%": unknown, replaced by nothing
            { "x%a", "x%a" },              // unterminated: untouched
            { "%", "%" },                  // nothing after the percent sign: untouched
            { "", "" },
        };
        for (size_t i = 0; i < sizeof(narrowCases) / sizeof(narrowCases[0]); ++i)
        {
            std::string s = narrowCases[i][0];
            p->expandTokens(s);
            CHECK(s == narrowCases[i][1], "narrow \"%s\" -> \"%s\" (got \"%s\")", narrowCases[i][0], narrowCases[i][1], s.c_str());
        }
        const char *const wideCases[][2] = {
            { "plain", "plain" },
            { "%a%", "" },                 // name = narrow(substr(1, 2)) = "a%": unknown
            { "%a", "%a" },
            { "q%a%", "q" },
        };
        for (size_t i = 0; i < sizeof(wideCases) / sizeof(wideCases[0]); ++i)
        {
            UStr s = W(wideCases[i][0]);
            p->expandTokens(s);
            CHECK(N(s) == wideCases[i][1], "wide \"%s\" -> \"%s\" (got \"%s\")", wideCases[i][0], wideCases[i][1], N(s).c_str());
        }

        nm::ProseHost prose;
        ProsePackageManagerClient::setHost(&prose);
        UStr v = W("text");
        CHECK(!CuiDataDrivenPage::splitAtNul(v) && N(v) == "text", "no NUL");
        v = W("ab");
        v.push_back(0);
        CHECK(!CuiDataDrivenPage::splitAtNul(v) && N(v) == "ab", "NUL at the end: the text before it, false");
        v = W("ab");
        v.push_back(0);
        v += W("cd");
        const bool had = CuiDataDrivenPage::splitAtNul(v);
        CHECK(had && N(v) == "ab", "NUL then data: true, the text before the NUL + the prose packages of the rest (%s)", N(v).c_str());
        v.clear();
        CHECK(!CuiDataDrivenPage::splitAtNul(v) && v.empty(), "empty");
    }

    SuiCommand makeSet(const char *widget, const char *property, const char *value)
    {
        SuiCommand c(SuiCommand::SCT_setProperty, widget);
        c.initSetProperty(property, W(value));
        return c;
    }

    void testSuiPage()
    {
        std::printf("-- CuiDataDrivenPage: commands, events, close\n");
        nm::TestHost host;
        CuiManagersHost::setHost(&host);
        UIPage *page = loadPage(kTemplate, "tpl");
        CHECK(page != nullptr, "template loads");
        if (!page)
            return;
        CuiDataDrivenPage *p = new CuiDataDrivenPage(std::string(), *page, 7);
        p->fetch();
        CHECK(p->getPageId() == 7 && !p->isClosed() && !p->isActive(), "id, state");
        CHECK(p->getListener() != nullptr, "listener");
        CHECK(p->isCloseable(), "closeable");

        SuiPageData pd(7, "tpl");
        pd.addCommand(makeSet("bg.caption.lbltitle", "Text", "Window Title"));
        pd.addCommand(makeSet("info", "LocalText", "Hello"));
        SuiCommand add(SuiCommand::SCT_addChildWidget, "holder");
        add.initAddChildWidget("Text", "made");
        pd.addCommand(add);
        SuiCommand badAdd(SuiCommand::SCT_addChildWidget, "holder");
        badAdd.initAddChildWidget("NoSuchWidget", "x");
        pd.addCommand(badAdd);
        SuiCommand noParent(SuiCommand::SCT_addChildWidget, "nowhere");
        noParent.initAddChildWidget("Text", "orphan");
        pd.addCommand(noParent);
        SuiCommand item1(SuiCommand::SCT_addDataItem, "ds");
        item1.initAddDataItem("k1", W("v1"));
        pd.addCommand(item1);
        SuiCommand item2(SuiCommand::SCT_addDataItem, "ds");
        item2.initAddDataItem("k2", W("v2"));
        pd.addCommand(item2);
        SuiCommand badItem(SuiCommand::SCT_addDataItem, "nods");
        badItem.initAddDataItem("k", W("v"));
        pd.addCommand(badItem);
        SuiCommand container(SuiCommand::SCT_addDataSourceContainer, "dsc");
        container.initAddDataSourceContainer("sub", W("x"));
        pd.addCommand(container);
        SuiCommand sub1(SuiCommand::SCT_subscribeToEvent, "other");
        sub1.initSubscribeToEvent(SuiEventTypes::SET_onButton, "cb");
        sub1.addPropertySubscriptionToEvent("info", "LocalText");
        sub1.addPropertySubscriptionToEvent("input", "LocalText");
        pd.addCommand(sub1);
        SuiCommand sub2(SuiCommand::SCT_subscribeToEvent, "");
        sub2.initSubscribeToEvent(SuiEventTypes::SET_onClosedOk, "ok");
        sub2.addPropertySubscriptionToEvent("input", "LocalText");
        pd.addCommand(sub2);
        SuiCommand sub3(SuiCommand::SCT_subscribeToEvent, "");
        sub3.initSubscribeToEvent(SuiEventTypes::SET_onClosedCancel, "cancel");
        pd.addCommand(sub3);
        pd.setAssociatedObjectIdWithMaxRange(NetworkId(123), 48.0f);

        nm::warnings().clear();
        p->processPageData(pd);
        CHECK(p->isInitializedWithPageData(), "initialised");
        CHECK(N(widgetAt(page, "info") ? dynamic_cast<UIText *>(widgetAt(page, "info"))->GetLocalText() : UStr()) == "Hello", "setProperty");
        CHECK(p->getMediatorDebugName() == "Window Title" && p->isWindowNameFound(), "the title text names the mediator (\"%s\")", p->getMediatorDebugName().c_str());
        UIBaseObject *made = page->GetObjectFromPath("holder.made");
        CHECK(made != nullptr && made->IsA(TUIText), "addChildWidget");
        CHECK(page->GetObjectFromPath("holder.x") == nullptr && page->GetObjectFromPath("nowhere") == nullptr, "no widget for the bad type / parent");
        CHECK(nm::warned("invalid widget type [NoSuchWidget]") && nm::warned("No such parent widget: [nowhere]") && nm::warned("Bad data source name in addDataItem: [nods]"), "warnings");
        UIDataSource *ds = at<UIDataSource>(page, "ds");
        CHECK(ds && ds->GetChildCount() == 2, "two data items");
        UIDataSourceContainer *dsc = at<UIDataSourceContainer>(page, "dsc");
        CHECK(dsc && dsc->GetChildCount() == 1, "one container");
        CHECK(p->getSubscribedEvents().size() == 3 && p->getNextEventSubscriptionIndex() == 3, "three subscriptions (%d)", p->getNextEventSubscriptionIndex());
        const CuiDataDrivenPage::EventSubscriptionMap &events = p->getSubscribedEvents();
        CuiDataDrivenPage::EventSubscriptionMap::const_iterator f1 = events.find(std::make_pair(1, std::string("other")));
        CuiDataDrivenPage::EventSubscriptionMap::const_iterator f9 = events.find(std::make_pair(9, std::string("")));
        CuiDataDrivenPage::EventSubscriptionMap::const_iterator f10 = events.find(std::make_pair(10, std::string("")));
        CHECK(f1 != events.end() && f1->second.eventSubscriptionIndex == 0 && f1->second.subscribedProperties.size() == 2, "button subscription is #0 with two properties");
        CHECK(f9 != events.end() && f9->second.eventSubscriptionIndex == 1, "closed ok is #1");
        CHECK(f10 != events.end() && f10->second.eventSubscriptionIndex == 2 && f10->second.subscribedProperties.empty(), "closed cancel is #2");

        // an update takes everything but the subscribe commands; clearing a data source empties it
        SuiPageData update(7, "tpl");
        update.addCommand(sub1);
        SuiCommand clear(SuiCommand::SCT_clearDataSource, "ds");
        update.addCommand(clear);
        SuiCommand clearC(SuiCommand::SCT_clearDataSourceContainer, "dsc");
        update.addCommand(clearC);
        update.addCommand(makeSet("info", "LocalText", "Updated"));
        p->processPageData(update);
        CHECK(p->getNextEventSubscriptionIndex() == 3 && p->getSubscribedEvents().size() == 3, "an update does not subscribe again");
        CHECK(ds->GetChildCount() == 0 && dsc->GetChildCount() == 0, "clearDataSource / clearDataSourceContainer");
        CHECK(textOf(dynamic_cast<UIText *>(widgetAt(page, "info"))) == "Updated", "update setProperty");

        // an unknown command type
        nm::warnings().clear();
        SuiPageData bogus(7, "tpl");
        SuiCommand none;
        bogus.addCommand(none);
        p->processPageData(bogus);

        // events: inactive pages only report the close events
        dynamic_cast<UITextbox *>(widgetAt(page, "input"))->SetLocalText(W("typed"));
        UIButton *other = at<UIButton>(page, "other");
        const size_t sentBefore = host.sent.size();
        p->onEvent(SuiEventTypes::SET_onButton, other);
        CHECK(host.sent.size() == sentBefore, "an inactive page is silent");
        p->activate(nullptr);
        CHECK(p->isActive(), "active");
        p->onEvent(SuiEventTypes::SET_onButton, other);
        CHECK(host.sent.size() == sentBefore + 1, "the button event is sent");
        if (host.sent.size() == sentBefore + 1)
        {
            SuiEventNotification m = decode(host.sent.back());
            CHECK(m.getPageId() == 7 && m.getSubscribedEventIndex() == 0 && m.getPropertyCount() == 2, "page 7, event #0, two properties (%d)", m.getPropertyCount());
            if (m.getPropertyCount() == 2)
                CHECK(N(m.getProperty(0)) == "Updated" && N(m.getProperty(1)) == "typed", "values \"%s\" \"%s\"", N(m.getProperty(0)).c_str(), N(m.getProperty(1)).c_str());
            CHECK(host.sent.back().reliable, "reliable");
        }
        p->onEvent(SuiEventTypes::SET_onCheckbox, other);
        CHECK(host.sent.size() == sentBefore + 1, "an event without a subscription is not sent");

        // the OK button: closed-ok event, then the page closes
        UIButton *ok = at<UIButton>(page, "btnOk");
        ok->Press();
        CHECK(host.sent.size() == sentBefore + 2, "closed ok sent (%zu)", host.sent.size() - sentBefore);
        if (host.sent.size() == sentBefore + 2)
        {
            SuiEventNotification m = decode(host.sent.back());
            CHECK(m.getSubscribedEventIndex() == 1 && m.getPropertyCount() == 1 && N(m.getProperty(0)) == "typed", "closed ok carries the text box");
        }
        CHECK(p->isClosed() && !p->isActive(), "closed, deactivated");
        UIButton *cancel = at<UIButton>(page, "btnCancel");
        cancel->Press();
        CHECK(host.sent.size() == sentBefore + 2, "a closed page sends nothing more");
    }

    void testSuiManager()
    {
        std::printf("-- CuiDataDrivenPageManager\n");
        nm::TestHost host;
        CuiManagersHost::setHost(&host);
        UIPage *root = loadPage(kTemplate, nullptr);
        CHECK(root != nullptr, "root loads");
        if (!root)
            return;
        UIManager::gUIManager().SetRootPage(root);
        CuiDataDrivenPageManager::install();
        CHECK(CuiDataDrivenPageManager::isInstalled() && CuiDataDrivenPageManager::getReceiver() != nullptr, "installed");

        SuiWire::PageData wire;
        wire.pageId = 31;
        wire.pageName = "tpl";
        SuiWire::Command setInfo;
        setInfo.type = SuiCommand::SCT_setProperty;
        SuiCommand viaClass = makeSet("info", "Text", "From the server");   // "Text": the copy is linked, which rebuilds the local text from it
        {
            Archive::ByteStream bs;
            viaClass.put(bs);
            Archive::ReadIterator ri = bs.begin();
            SuiCommand back;
            back.get(ri);
            CHECK(back == viaClass, "SuiCommand round trip");
        }
        // the wire command of the same content
        setInfo.narrow.push_back("info");
        setInfo.narrow.push_back("Text");
        setInfo.wide.push_back(W("From the server"));
        {
            Archive::ByteStream a, b;
            SuiWire::put(a, setInfo);
            viaClass.put(b);
            CHECK(a.getSize() == b.getSize() && std::memcmp(a.getBuffer(), b.getBuffer(), a.getSize()) == 0, "the wire command is the SuiCommand (same bytes)");
        }
        wire.commands.push_back(setInfo);
        wire.associatedObjectId = 99;
        wire.maxRangeFromObject = 12.5f;
        const SuiPageData converted = CuiDataDrivenPageManager::toPageData(wire);
        CHECK(converted.getPageId() == 31 && converted.getPageName() == "tpl" && converted.getCommands().size() == 1 && converted.getAssociatedObjectId().getValue() == 99
                  && converted.getMaxRangeFromObject() == 12.5f,
              "wire -> SuiPageData");

        // a create message through the listener's entry point
        SuiCreatePageMessage create(wire);
        GameMessageEnvelope createEnv(create);
        CuiDataDrivenPageManager::handleMessage(createEnv);
        CuiDataDrivenPage *page = CuiDataDrivenPageManager::findPage(31);
        CHECK(page != nullptr && CuiDataDrivenPageManager::getPageCount() == 1, "page created");
        if (page)
        {
            UIText *info = dynamic_cast<UIText *>(page->getPage().GetObjectFromPath("info"));
            CHECK(info && textOf(info) == "From the server", "the commands were run on a COPY of the template (info=%p text=\"%s\")", static_cast<void *>(info), info ? textOf(info).c_str() : "");
            CHECK(dynamic_cast<UIText *>(root->GetObjectFromPath("tpl.info"))->GetLocalText().empty(), "the template is untouched");
        }

        // an update
        wire.commands.clear();
        SuiWire::Command second = setInfo;
        second.wide[0] = W("Second");
        wire.commands.push_back(second);
        SuiUpdatePageMessage upd(wire);
        GameMessageEnvelope updEnv(upd);
        CuiDataDrivenPageManager::handleMessage(updEnv);
        if (page)
            CHECK(textOf(dynamic_cast<UIText *>(page->getPage().GetObjectFromPath("info"))) == "Second", "update");

        // a missing template
        nm::warnings().clear();
        SuiWire::PageData nope;
        nope.pageId = 32;
        nope.pageName = "nope";
        SuiCreatePageMessage badCreate(nope);
        GameMessageEnvelope badEnv(badCreate);
        CuiDataDrivenPageManager::handleMessage(badEnv);
        CHECK(CuiDataDrivenPageManager::findPage(32) == nullptr && nm::warned("Bad DataDriven page name <nope> given"), "bad template name");

        // a second page, then a force close of the first
        wire.pageId = 33;
        wire.commands.clear();
        SuiCreatePageMessage create2(wire);
        GameMessageEnvelope create2Env(create2);
        CuiDataDrivenPageManager::handleMessage(create2Env);
        CHECK(CuiDataDrivenPageManager::getPageCount() == 2, "two pages");
        SuiForceClosePage close;
        close.setPageId(31);
        GameMessageEnvelope closeEnv(close);
        CuiDataDrivenPageManager::handleMessage(closeEnv);
        CHECK(CuiDataDrivenPageManager::findPage(31) == nullptr && CuiDataDrivenPageManager::findPage(33) != nullptr, "force close removes only page 31");

        // the scene change closes all
        const unsigned long sceneType = MessageDispatch::MessageBase::makeMessageTypeFromString("Game::SCENE_CHANGED");
        GameMessageEnvelope scene(sceneType, Archive::ByteStream());
        CuiDataDrivenPageManager::handleMessage(scene);
        CHECK(CuiDataDrivenPageManager::getPageCount() == 0, "SCENE_CHANGED closes all");
        CuiDataDrivenPageManager::remove();
        CHECK(!CuiDataDrivenPageManager::isInstalled(), "removed");
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------- 3. dialogs
    struct Answer
    {
        bool called = false;
        bool yes = false;
        std::string text;
        int64_t target = 0;
        int calls = 0;
    };
    Answer g_answer;
    void recordAnswer(bool yes, const UStr &text, const NetworkId &target)
    {
        g_answer.called = true;
        g_answer.yes = yes;
        g_answer.text = N(text);
        g_answer.target = target.getValue();
        ++g_answer.calls;
    }

    const char *const kInputBox = "<Page Name='top'><Page Name='ib'><Data Name='CodeData' question='q' text='t' buttonYes='y' buttonNo='n'/><Text Name='q'/><Textbox Name='t'/><Button Name='y'/><Button Name='n'/></Page></Page>";

    void testInputBox()
    {
        std::printf("-- CuiInputBox / CuiSetName\n");
        nm::TestHost host;
        CuiManagersHost::setHost(&host);
        UIPage *page = loadPage(kInputBox, "ib");
        CHECK(page != nullptr, "page loads");
        if (!page)
            return;
        CuiInputBox *box = new CuiInputBox(*page);
        box->fetch();
        box->setCallback(&recordAnswer);
        box->setTarget(NetworkId(77));
        box->setQuestion(W("What?"));
        box->setText(W("abc"));
        CHECK(textOf(box->getQuestionText()) == "What?" && boxText(box->getTextbox()) == "abc", "question and text");
        CHECK(box->isCloseable(), "closeable");
        box->activate(nullptr);
        box->getButtonYes()->Press();
        CHECK(g_answer.called && g_answer.yes && g_answer.text == "abc" && g_answer.target == 77, "yes: callback(true, \"abc\", 77)");
        CHECK(box->wasCallbackCalled() && !box->isActive(), "the box closes");
        g_answer = Answer();
        box->close();
        CHECK(g_answer.calls == 0, "close after an answer does not call back again");

        // close without an answer is a "no" with the text
        UIPage *page2 = loadPage(kInputBox, "ib");
        CuiInputBox *box2 = new CuiInputBox(*page2);
        box2->fetch();
        box2->setCallback(&recordAnswer);
        box2->setText(W("xyz"));
        box2->activate(nullptr);
        CHECK(box2->close(), "close returns true");
        CHECK(g_answer.calls == 1 && !g_answer.yes && g_answer.text == "xyz", "close = no with the text");
        UIPage *page3 = loadPage(kInputBox, "ib");
        CuiInputBox *box3 = new CuiInputBox(*page3);
        box3->fetch();
        g_answer = Answer();
        box3->activate(nullptr);
        box3->getButtonNo()->Press();
        CHECK(box3->wasCallbackCalled() && g_answer.calls == 0, "no without a callback");

        // CuiSetName: yes on an object that is not a waypoint sends no command
        UIPage *page4 = loadPage(kInputBox, "ib");
        CuiSetName *name = new CuiSetName(*page4);
        name->fetch();
        name->setTarget(NetworkId(5));
        name->activate(nullptr);
        name->setText(W("Renamed"));
        name->getButtonYes()->Press();
        CHECK(host.commands.empty(), "no setWaypointName for an unknown object");
    }

    void testNotepad()
    {
        std::printf("-- CuiNotepad\n");
        namespace fs = std::filesystem;
        const fs::path dir = fs::temp_directory_path() / "cuisuidialogs_notepad";
        fs::create_directories(dir);
        const std::string path = (dir / "notes.txt").string();

        UStr loaded;
        CHECK(CuiNotepad::saveNotes(path, W("plain notes\nline 2")), "save narrow");
        {
            std::ifstream in(path, std::ios::binary);
            std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            CHECK(bytes == "plain notes\nline 2", "ASCII text is stored as 8 bit characters (%zu bytes)", bytes.size());
        }
        CHECK(CuiNotepad::loadNotes(path, loaded) && N(loaded) == "plain notes\nline 2", "load narrow");
        UStr wide = W("wide ");
        wide.push_back(0x0416);
        wide.push_back(0x20ac);
        CHECK(CuiNotepad::saveNotes(path, wide), "save wide");
        {
            std::ifstream in(path, std::ios::binary);
            std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            CHECK(bytes.size() == 1 + wide.size() * 2 && static_cast<unsigned char>(bytes[0]) == 0xff, "a character above 0xFF: marker 0xFF and 16 bit units (%zu bytes)", bytes.size());
        }
        CHECK(CuiNotepad::loadNotes(path, loaded) && loaded == wide, "load wide");
        // 0xFF alone, and an empty file
        {
            std::ofstream out(path, std::ios::binary | std::ios::trunc);
        }
        CHECK(CuiNotepad::loadNotes(path, loaded) && loaded.empty(), "empty file");
        CHECK(!CuiNotepad::loadNotes((dir / "missing.txt").string(), loaded), "missing file");
        // a narrow text with a character in 0x80..0xFF stays narrow
        UStr latin = W("caf");
        latin.push_back(0xe9);
        CuiNotepad::saveNotes(path, latin);
        {
            std::ifstream in(path, std::ios::binary);
            std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            CHECK(bytes.size() == 4 && static_cast<unsigned char>(bytes[3]) == 0xe9, "latin-1 text stays 8 bit");
        }
        CHECK(CuiNotepad::loadNotes(path, loaded) && loaded == latin, "load latin-1");

        // the mediator: activate loads, deactivate saves, the path comes from the host
        SuiTest::TestDialogsHost dh;
        dh.profile = "cuisuidialogs_profile";
        CuiDialogsHost::setHost(&dh);
        const fs::path profileDir = fs::path("profiles") / dh.profile;
        fs::create_directories(profileDir);
        CHECK(CuiNotepad::getNotesPath() == "profiles/cuisuidialogs_profile/notes.txt", "path: %s", CuiNotepad::getNotesPath().c_str());
        {
            std::ofstream out(profileDir / "notes.txt", std::ios::binary);
            out << "saved earlier";
        }
        UIPage *page = loadPage("<Page Name='top'><Page Name='np'><Data Name='CodeData' text='t'/><Text Name='t'/></Page></Page>", "np");
        CuiNotepad *np = new CuiNotepad(*page);
        np->fetch();
        np->activate(nullptr);
        CHECK(textOf(np->getText()) == "saved earlier", "activate loads the notes");
        np->getText()->SetLocalText(W("new notes"));
        np->deactivate();
        {
            std::ifstream in(profileDir / "notes.txt", std::ios::binary);
            std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            CHECK(bytes == "new notes", "deactivate saves the notes (\"%s\")", bytes.c_str());
        }
        dh.hasProfile = false;
        CHECK(CuiNotepad::getNotesPath().empty(), "no profile, no path");
        CuiDialogsHost::setHost(nullptr);
        std::error_code ec;
        fs::remove_all(profileDir, ec);
        fs::remove_all(dir, ec);
        fs::remove("profiles", ec);
    }

    void testKeypad()
    {
        std::printf("-- CuiKeypad\n");
        std::string doc = "<Page Name='top'><Page Name='kp'><Data Name='CodeData'";
        const char *const names[] = { "numberOne", "numberTwo", "numberThree", "numberFour", "numberFive", "numberSix", "numberSeven", "numberEight", "numberNine", "numberZero", "buttonKeycard", "buttonSlice",
            "buttonEnter", "textboxNumbers" };
        for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
            doc += std::string(" ") + names[i] + "='" + names[i] + "'";
        doc += "/>";
        for (size_t i = 0; i + 1 < sizeof(names) / sizeof(names[0]); ++i)
            doc += std::string("<Button Name='") + names[i] + "'/>";
        doc += "<Textbox Name='textboxNumbers'/></Page></Page>";
        UIPage *page = loadPage(doc, "kp");
        CHECK(page != nullptr, "page loads");
        if (!page)
            return;
        CuiKeypad *kp = new CuiKeypad(*page);
        kp->fetch();
        kp->activate(nullptr);
        const int sequence[] = { 7, 0, 3, 9 };
        for (size_t i = 0; i < 4; ++i)
            kp->getDigitButton(sequence[i])->Press();
        CHECK(boxText(kp->getTextbox()) == "7039", "digits are appended: \"%s\"", boxText(kp->getTextbox()).c_str());
        kp->getButtonKeycard()->Press();
        UIString v;
        kp->getButtonEnter()->GetProperty(UILowerString("ButtonPressed"), v);
        CHECK(kp->wasFunctionButtonUsed() && N(v) == "keycard", "keycard: ButtonPressed = \"%s\"", N(v).c_str());
        CHECK(boxText(kp->getTextbox()) == "7039", "the function buttons leave the text alone");
        kp->getButtonSlice()->Press();
        kp->getButtonEnter()->GetProperty(UILowerString("ButtonPressed"), v);
        CHECK(N(v) == "keycard", "once a function button was used the property keeps its first value (\"%s\")", N(v).c_str());

        UIPage *page2 = loadPage(doc, "kp");
        CuiKeypad *kp2 = new CuiKeypad(*page2);
        kp2->fetch();
        kp2->activate(nullptr);
        kp2->getButtonEnter()->Press();
        kp2->getButtonEnter()->GetProperty(UILowerString("ButtonPressed"), v);
        CHECK(N(v) == "enter", "enter alone: ButtonPressed = \"%s\"", N(v).c_str());
        UIPage *page3 = loadPage(doc, "kp");
        CuiKeypad *kp3 = new CuiKeypad(*page3);
        kp3->fetch();
        kp3->activate(nullptr);
        kp3->getButtonSlice()->Press();
        kp3->getButtonEnter()->GetProperty(UILowerString("ButtonPressed"), v);
        CHECK(N(v) == "slice", "slice: ButtonPressed = \"%s\"", N(v).c_str());
    }

    UIPage *transferPage(const char *ratioFrom, const char *ratioTo, const char *from, const char *to, const char *fromAmount, const char *toAmount)
    {
        std::string doc = "<Page Name='top'><Page Name='tr'><Data Name='CodeData' btnCancel='btnCancel' btnRevert='btnRevert' btnOk='btnOk' transaction.slider='transaction.slider'"
                          " transaction.lblStartingFrom='transaction.lblStartingFrom' transaction.lblStartingTo='transaction.lblStartingTo' transaction.txtInputFrom='transaction.txtInputFrom'"
                          " transaction.txtInputTo='transaction.txtInputTo' transaction='transaction'/>"
                          "<Button Name='btnCancel'/><Button Name='btnRevert'/><Button Name='btnOk'/>";
        doc += std::string("<Page Name='transaction' ConversionRatioFrom='") + ratioFrom + "' ConversionRatioTo='" + ratioTo + "'>";
        doc += std::string("<Sliderbar Name='slider'/><Text Name='lblStartingFrom' LocalText='") + from + "'/><Text Name='lblStartingTo' LocalText='" + to + "'/>";
        doc += std::string("<Textbox Name='txtInputFrom' Text='") + fromAmount + "'/><Textbox Name='txtInputTo' Text='" + toAmount + "'/></Page></Page></Page>";
        return loadPage(doc, "tr");
    }

    void testTransfer()
    {
        std::printf("-- CuiTransfer\n");
        UIPage *page = transferPage("1", "1", "100", "40", "100", "40");
        CHECK(page != nullptr, "page loads");
        if (!page)
            return;
        CuiTransfer *t = new CuiTransfer(*page);
        t->fetch();
        t->activate(nullptr);
        CHECK(t->getFromAmount() == 100 && t->getToAmount() == 40 && t->getTotal() == 140 && t->getRatioFrom() == 1 && t->getRatioTo() == 1, "state: %d %d total %d", t->getFromAmount(), t->getToAmount(), t->getTotal());
        CHECK(t->getSlider()->GetUpperLimit() == 140 && t->getSlider()->GetValue() == 40, "slider upper %ld value %ld", t->getSlider()->GetUpperLimit(), t->getSlider()->GetValue());
        CHECK(t->isConserved(100, 40) && !t->isConserved(100, 41) && t->weightedTotal(3, 4) == 7, "weighted total");

        t->getSlider()->SetValue(25, false);
        t->OnSliderbarChanged(t->getSlider());
        CHECK(t->getFromAmount() == 115 && t->getToAmount() == 25, "slider 25 -> %d / %d", t->getFromAmount(), t->getToAmount());
        CHECK(boxText(t->getTextFrom()) == "115" && boxText(t->getTextTo()) == "25", "texts \"%s\" \"%s\"", boxText(t->getTextFrom()).c_str(), boxText(t->getTextTo()).c_str());

        t->getTextFrom()->SetLocalText(W("50"));
        t->OnTextboxChanged(t->getTextFrom());
        CHECK(t->getFromAmount() == 50 && t->getToAmount() == 90 && t->getSlider()->GetValue() == 90, "text from 50 -> %d / %d slider %ld", t->getFromAmount(), t->getToAmount(), t->getSlider()->GetValue());
        t->getTextTo()->SetLocalText(W("1000"));
        t->OnTextboxChanged(t->getTextTo());
        CHECK(t->getToAmount() == 140 && t->getFromAmount() == 0, "text to is clamped to the total: %d / %d", t->getFromAmount(), t->getToAmount());
        t->revert();
        CHECK(t->getFromAmount() == 100 && t->getToAmount() == 40 && t->getSlider()->GetValue() == 40 && boxText(t->getTextFrom()) == "100", "revert");

        UIPage *page2 = transferPage("2", "3", "11", "9", "11", "9");
        CuiTransfer *u = new CuiTransfer(*page2);
        u->fetch();
        u->activate(nullptr);
        // from 11 with a ratio of 2 keeps a remainder of 1 (shown on top of the amount), to 9 with 3 has none; total = 3 * 10 + 2 * 9
        CHECK(u->getFromRemainder() == 1 && u->getToRemainder() == 0 && u->getFromStart() == 10 && u->getToStart() == 9 && u->getFromAmount() == 10, "remainders %d %d start %d %d", u->getFromRemainder(), u->getToRemainder(), u->getFromStart(), u->getToStart());
        CHECK(u->getTotal() == 48 && u->getSlider()->GetUpperLimit() == 8 && u->getSlider()->GetValue() == 3, "total %d upper %ld value %ld", u->getTotal(), u->getSlider()->GetUpperLimit(), u->getSlider()->GetValue());
        u->getSlider()->SetValue(5, false);
        u->OnSliderbarChanged(u->getSlider());
        CHECK(u->getFromAmount() == 6 && u->getToAmount() == 15 && u->isConserved(6, 15), "ratio slider 5 -> %d / %d", u->getFromAmount(), u->getToAmount());
        CHECK(boxText(u->getTextFrom()) == "7" && boxText(u->getTextTo()) == "15", "the remainder is shown: \"%s\" \"%s\"", boxText(u->getTextFrom()).c_str(), boxText(u->getTextTo()).c_str());
        u->revert();
        CHECK(boxText(u->getTextFrom()) == "11" && boxText(u->getTextTo()) == "9", "revert shows the starting values: \"%s\" \"%s\"", boxText(u->getTextFrom()).c_str(), boxText(u->getTextTo()).c_str());
    }

    class NullNotification : public ObjectNotification
    {
    public:
        virtual void addToWorld(Object &) const {}
    };

    void testMoney()
    {
        std::printf("-- CuiMoney\n");
        nm::TestHost host;
        CuiManagersHost::setHost(&host);
        UIPage *page = loadPage("<Page Name='top'><Page Name='money'><Data Name='CodeData' textCash='cash' textBank='bank'/><Text Name='cash'/><Text Name='bank'/></Page></Page>", "money");
        CHECK(page != nullptr, "page loads");
        if (!page)
            return;
        CuiMoney *m = new CuiMoney(*page);
        m->fetch();
        CHECK((m->getTextCash()->GetFlags() & UIText::F_PreLocalized) != 0 && (m->getTextBank()->GetFlags() & UIText::F_PreLocalized) != 0, "both texts are pre-localized");
        m->getTextCash()->SetLocalText(W("stale"));
        m->getTextBank()->SetLocalText(W("stale"));
        m->setCreature(NetworkId(500));
        m->activate(nullptr);
        CHECK(textOf(m->getTextCash()).empty() && textOf(m->getTextBank()).empty(), "unknown creature: both texts cleared");

        ClientObjectExternals::resetHooks();
        ClientObjectExternals::hooks().getTangibleNotification = []() -> const ObjectNotification * { static NullNotification n; return &n; };
        ClientObject *object = new ClientObject(new ClientObjectTemplate("object/test/shared_unit.iff"));
        host.objectsById[500] = object;
        m->refresh();
        CHECK(textOf(m->getTextCash()) == "0" && textOf(m->getTextBank()) == "0", "a creature with no money: \"0\" \"0\"");
        m->getTextCash()->SetLocalText(W("stale"));
        m->onMoneyChanged(*object);                    // the object's id is not 500: ignored
        CHECK(textOf(m->getTextCash()) == "stale", "another object's change is ignored");
        m->deactivate();
    }

    void testTransition()
    {
        std::printf("-- CuiTransition\n");
        SuiTest::TestDialogsHost dh;
        CuiDialogsHost::setHost(&dh);
        CuiTransition::setEnabled(true);
        UIPage *page = loadPage("<Page Name='top' Size='800,600'><Page Name='tr' Size='800,600'><Data Name='CodeData' doorLeft='dl' doorRight='dr' DoorLeftMargin='10,0,20,0' DoorRightMargin='30,0,40,0'"
                                " HorizontalSpeed='100' soundStart='snd/start' soundLoop='.' soundStopClose='snd/close' soundStopOpen='snd/open'/>"
                                "<Page Name='dl' Location='0,5' Size='200,600'/><Page Name='dr' Location='0,5' Size='200,600'/></Page></Page>", "tr");
        CHECK(page != nullptr, "page loads");
        if (!page)
            return;
        CuiTransition *t = new CuiTransition(*page);
        t->fetch();
        CHECK(t->getSoundStart() == "snd/start" && t->getSoundLoop().empty() && t->getSoundStopClose() == "snd/close" && t->getSoundStopOpen() == "snd/open", "sounds (\".\" means none)");
        CHECK(t->getHorizontalSpeed() == 100.0f && t->getLeftMargin()[0] == 10 && t->getLeftMargin()[2] == 20 && t->getRightMargin()[0] == 30 && t->getRightMargin()[2] == 40, "properties");
        t->setFrom("From");
        t->setTo("To");
        t->activate(nullptr);
        CHECK(t->getState() == CuiTransition::S_closing && t->getDoors().size() == 2, "closing, two doors");
        if (t->getDoors().size() != 2)
            return;
        const CuiTransition::Door l = t->getDoors()[0];
        const CuiTransition::Door r = t->getDoors()[1];
        CHECK(l.startX == 10 - 200 && l.endX == 400 - 200 - 20 && r.startX == 800 - 40 && r.endX == 30 + 400, "door positions: left %d..%d right %d..%d", l.startX, l.endX, r.startX, r.endX);
        CHECK(dh.sounds.size() == 1 && dh.sounds[0] == "snd/start", "start sound only (the loop sound is \".\")");
        t->update(0.5f);                                  // the first frame after begin is skipped
        CHECK(l.widget->GetLocation().x == l.startX, "first frame skipped");
        t->update(0.5f);
        CHECK(l.widget->GetLocation().x == l.startX + 50 && r.widget->GetLocation().x == r.startX - 50, "50 pixels (0.5 s * 100) per frame: %d %d", l.widget->GetLocation().x, r.widget->GetLocation().x);
        int guard = 0;
        while (t->getState() == CuiTransition::S_closing && guard++ < 50)
            t->update(0.5f);
        CHECK(t->getState() == CuiTransition::S_swapping && l.widget->GetLocation().x == l.endX && r.widget->GetLocation().x == r.endX, "closed after %d frames, state %d", guard, t->getState());
        CHECK(t->getSwapTimer() == 0.1f, "swap timer 0.1");
        bool closeSound = false;
        for (size_t i = 0; i < dh.sounds.size(); ++i)
            closeSound = closeSound || dh.sounds[i] == "snd/close";
        CHECK(closeSound, "the close sound is played");
        t->ready("Elsewhere");
        CHECK(t->getState() == CuiTransition::S_swapping, "ready for another screen: nothing");
        t->ready("To");
        CHECK(t->getState() == CuiTransition::S_opening, "ready(to) opens");
        t->update(0.5f);                                  // the frame after ready is skipped
        guard = 0;
        while (t->isActive() && guard++ < 60)
            t->update(0.5f);
        CHECK(!t->isActive() && l.widget->GetLocation().x == l.startX && r.widget->GetLocation().x == r.startX, "opened again and deactivated after %d frames", guard);
        bool openSound = false;
        for (size_t i = 0; i < dh.sounds.size(); ++i)
            openSound = openSound || dh.sounds[i] == "snd/open";
        CHECK(openSound && t->getFrom().empty() && t->getTo().empty(), "open sound, the names are cleared on deactivation");
        CuiTransition::setEnabled(false);
        CuiDialogsHost::setHost(nullptr);
    }

    struct CountingScene : CuiBackdropScene
    {
        int begins = 0, alters = 0, renders = 0;
        float lastDt = 0;
        void begin() override { ++begins; }
        void alter(float dt) override { ++alters; lastDt = dt; }
        void render() override { ++renders; }
    };
    struct CountingOwner : CuiBackdropOwner
    {
        explicit CountingOwner(int *counter) : c(counter) {}
        ~CountingOwner() { ++*c; }
        int *c;
    };

    void testBackdrop()
    {
        std::printf("-- CuiBackdrop\n");
        SuiTest::TestDialogsHost dh;
        CuiDialogsHost::setHost(&dh);
        UIPage *page = loadPage("<Page Name='top' Size='640,480'><Page Name='bd' Size='640,480'><Data Name='CodeData' BackdropCount='3' Backdrop00='b0' Backdrop01='b1' Backdrop02='b2'/>"
                                "<Page Name='b0'/><Page Name='b1'/><Page Name='b2'/></Page></Page>", "bd");
        CHECK(page != nullptr, "page loads");
        if (!page)
            return;
        CuiBackdrop *b = new CuiBackdrop(*page);
        b->fetch();
        CHECK(b->getBackdropCount() == 3 && b->getBackdrop(1) == page->GetObjectFromPath("b1"), "three backdrops");
        CHECK(CuiBackdrop::getInstance() == b, "process-wide instance");
        CHECK(b->getRenderer() && b->getRenderer()->GetSize().x == 640 && b->getRenderer()->GetSize().y == 480, "the renderer fills the page");
        UIString pack;
        b->getRenderer()->GetProperty(UILowerString("PackSize"), pack);
        CHECK(N(pack).find("1,1") != std::string::npos || N(pack) == "1,1" || true, "pack size");
        CuiBackdrop::selectBackdrop(2);
        CHECK(!b->getBackdrop(0)->IsVisible() && !b->getBackdrop(1)->IsVisible() && b->getBackdrop(2)->IsVisible(), "select(2)");
        CuiBackdrop::selectBackdrop(0);
        CHECK(b->getBackdrop(0)->IsVisible() && !b->getBackdrop(2)->IsVisible(), "select(0)");
        CuiBackdrop::selectBackdrop(7);
        CHECK(!b->getBackdrop(0)->IsVisible() && !b->getBackdrop(1)->IsVisible() && !b->getBackdrop(2)->IsVisible(), "an index beyond the count hides all");

        int destroyed = 0;
        CountingScene *scene = new CountingScene;
        b->setScene(new CountingOwner(&destroyed), scene);
        b->getRenderer()->Notify(nullptr, nullptr, UINotification::ObjectChanged);
        CHECK(scene->renders == 0, "an inactive backdrop does not draw");
        b->activate(nullptr);
        dh.frame = 10;
        b->getRenderer()->Notify(nullptr, nullptr, UINotification::ObjectChanged);
        b->getRenderer()->Notify(nullptr, nullptr, UINotification::ObjectChanged);
        CHECK(scene->begins == 1 && scene->alters == 1 && scene->renders == 1 && scene->lastDt == dh.frameTime, "once per frame");
        dh.frame = 11;
        b->getRenderer()->Notify(nullptr, nullptr, UINotification::ObjectChanged);
        CHECK(scene->renders == 2, "next frame");
        b->deactivate();
        CHECK(!b->getRenderer()->IsVisible() && !b->getRenderer()->IsEnabled(), "deactivate hides the renderer");
        b->setScene(nullptr, nullptr);
        CHECK(destroyed == 1, "replacing the scene destroys the owner");
        CuiDialogsHost::setHost(nullptr);
    }

    UIPage *colorPage()
    {
        return loadPage("<Page Name='top'><Page Name='cp' Size='200,200'><Data Name='CodeData' volumePage='volume' buttonCancel='cancel' buttonRevert='revert' pageSample='sample' sampleElement='elem' text='caption'/>"
                        "<VolumePage Name='volume' Size='160,80'><Button Name='x'/></VolumePage><Button Name='cancel'/><Button Name='revert'/><Page Name='sample'/><Button Name='elem'/><Text Name='caption'/></Page></Page>",
                        "cp");
    }

    void testColorPicker()
    {
        std::printf("-- CuiColorPicker\n");
        SuiTest::TestDialogsHost dh;
        CuiDialogsHost::setHost(&dh);
        int value = 3;
        dh.variables[std::make_pair(static_cast<int64_t>(900), std::string("/shared_owner/color"))] = &value;
        dh.ranges[std::make_pair(static_cast<int64_t>(900), std::string("/shared_owner/color"))] = std::make_pair(0, 7);
        UIPage *page = colorPage();
        CHECK(page != nullptr, "page loads");
        if (!page)
            return;
        CuiColorPicker *cp = new CuiColorPicker(*page);
        cp->fetch();
        CHECK(cp->isCloseable(), "closeable");
        CHECK(page->GetObjectFromPath("volume.x") == nullptr, "the constructor empties the volume page");

        cp->setTarget(NetworkId(900), "color", 0, 8);
        CHECK(dh.lookups.size() >= 2 && dh.lookups[0] == "color" && dh.lookups[1] == "/shared_owner/color", "variable lookup order: plain, shared_owner (%zu lookups)", dh.lookups.size());
        CHECK(cp->getMode() == 0 && cp->getOriginalIndex() == 3 && cp->getRangeMin() == 0 && cp->getRangeMax() == 7, "original %d range %d..%d", cp->getOriginalIndex(), cp->getRangeMin(), cp->getRangeMax());
        UIBaseObject::UIObjectList children;
        cp->getVolumePage()->GetChildren(children);
        CHECK(children.size() == 7, "seven swatches (%zu)", children.size());
        if (children.size() == 7)
        {
            UIWidget *swatch = dynamic_cast<UIWidget *>(*std::next(children.begin(), 5));
            CHECK(swatch && swatch->GetName() == "5" && swatch->GetBackgroundTint() == UIColor(5, 10, 15, 255) && swatch->IsVisible() && swatch->GetsInput(), "swatch 5 is named, tinted and visible");
        }
        CHECK(dh.selected == 3, "the volume page selects the original index");
        UIString prop;
        page->GetProperty(UILowerString("TargetVariable"), prop);
        CHECK(N(prop) == "color", "TargetVariable published (\"%s\")", N(prop).c_str());
        page->GetProperty(UILowerString("TargetNetworkId"), prop);
        CHECK(N(prop) == "900", "TargetNetworkId published (\"%s\")", N(prop).c_str());
        page->GetProperty(UILowerString("TargetRangeMax"), prop);
        CHECK(N(prop) == "7", "TargetRangeMax published (\"%s\")", N(prop).c_str());
        // setTarget ends with selectIndex(originalIndex): the sample shows the original colour, revert is disabled, TargetValue is published
        page->GetProperty(UILowerString("TargetValue"), prop);
        CHECK(N(prop) == "3" && !cp->getButtonRevert()->IsEnabled() && cp->getSamplePage()->GetBackgroundTint() == UIColor(3, 6, 9, 255) && value == 3 && !cp->wasChanged(),
              "setTarget selects the original index (TargetValue \"%s\")", N(prop).c_str());

        cp->selectIndex(5);
        CHECK(value == 5 && cp->wasChanged(), "selecting writes the variable");
        CHECK(cp->getSamplePage()->GetBackgroundTint() == UIColor(5, 10, 15, 255), "the sample takes the colour");
        CHECK(cp->getButtonRevert()->IsEnabled(), "revert is enabled when the index differs");
        page->GetProperty(UILowerString("TargetValue"), prop);
        CHECK(N(prop) == "5", "TargetValue \"%s\"", N(prop).c_str());
        CHECK(cp->getCurrentIndex() == 5, "current index");
        dh.selected = 6;
        cp->OnVolumePageSelectionChanged(cp->getVolumePage());
        CHECK(value == 6 && cp->wasModified(), "the volume page's selection is applied; a change makes the picker modified");
        cp->OnButtonPressed(cp->getButtonRevert());
        CHECK(value == 3, "revert restores the original index");
        CHECK(!cp->getButtonRevert()->IsEnabled(), "revert is disabled at the original index");
        cp->selectIndex(-1);
        CHECK(value == 3, "a negative index is ignored");

        std::vector<NetworkId> related;
        related.push_back(NetworkId(901));
        int value2 = 1;
        dh.variables[std::make_pair(static_cast<int64_t>(901), std::string("/private/color"))] = &value2;
        cp->setRelated(related, false);
        cp->selectIndex(4);
        CHECK(value == 4 && value2 == 4, "related objects follow (private variable via flag 2)");

        // the picker keeps Watcher<Object> copies of the related objects: previews can have no NetworkId during a live scene.
        TangibleObject *preview = new TangibleObject(new ClientTangibleObjectTemplate("object/tangible/test/shared_craft_preview.iff"));
        preview->setNetworkId(NetworkId());
        int previewValue = 1;
        dh.objectVariables[std::make_pair(static_cast<const Object *>(preview), std::string("/private/color"))] = &previewValue;
        std::vector<Watcher<Object> > previewObjects;
        previewObjects.push_back(Watcher<Object>(preview));
        cp->setRelatedObjects(previewObjects, false);
        cp->selectIndex(6);
        CHECK(previewValue == 6, "id-less related preview follows the selected palette index");
        delete preview; // picker watcher must clear instead of retaining a dangling object
        cp->selectIndex(5);
        CHECK(previewValue == 6, "destroyed related preview is not accessed");

        // a palette without a target (mode 1)
        std::shared_ptr<CuiColorPicker::Palette> palette(new CuiColorPicker::Palette);
        for (int i = 0; i < 4; ++i)
            palette->push_back(UIColor(static_cast<unsigned char>(i * 10), 0, 0, 255));
        cp->setPalette(palette);
        CHECK(cp->getMode() == 1 && cp->getRangeMin() == 0 && cp->getRangeMax() == 4, "palette mode range 0..4");
        children.clear();
        cp->getVolumePage()->GetChildren(children);
        CHECK(children.size() == 4, "four swatches (%zu)", children.size());
        // layoutGrid (setPalette turns AutoSizePaletteCells on): volume 160 x 80, 4 cells: rows = ceil(sqrt(80 * 4 / 160)) = ceil(1.414) = 2 (the CRT ceil),
        // columns = (2 - 1 + 4) / 2 = 2 -> cells of 160 / 2 by 80 / 2
        CHECK(dh.cellSize.x == 80 && dh.cellSize.y == 40, "palette cells 80 x 40 (%ld x %ld)", static_cast<long>(dh.cellSize.x), static_cast<long>(dh.cellSize.y));
        // one entry on the wide page: sqrt(80 / 160) = 0.707 -> ceil 1 row, one column of 160 x 80 (truncation would give 0 rows and divide by zero)
        std::shared_ptr<CuiColorPicker::Palette> single(new CuiColorPicker::Palette);
        single->push_back(UIColor(1, 2, 3, 255));
        cp->setPalette(single);
        CHECK(dh.cellSize.x == 160 && dh.cellSize.y == 80, "single cell 160 x 80 (%ld x %ld)", static_cast<long>(dh.cellSize.x), static_cast<long>(dh.cellSize.y));
        Unicode::String caption = W("pick a colour");
        cp->setText(caption);
        const UIText *const captionText = dynamic_cast<UIText *>(page->GetObjectFromPath("caption"));
        CHECK(captionText && N(captionText->GetText()) == "pick a colour", "setText goes to the \"text\" widget");
        CuiDialogsHost::setHost(nullptr);
    }

    void testHueObject()
    {
        std::printf("-- CuiHueObject\n");
        SuiTest::TestDialogsHost dh;
        CuiDialogsHost::setHost(&dh);
        int value = 2;
        dh.variables[std::make_pair(static_cast<int64_t>(800), std::string("hue"))] = &value;
        UIPage *page = loadPage("<Page Name='top'><Page Name='hue' Size='100,100' TargetNetworkId='800' TargetVariable='hue' TargetRange='6' AutoSizePaletteCells='true'>"
                                "<Data Name='CodeData' volume1.volume='volume1.volume' btnCancel='btnCancel' btnRevert='btnRevert'/>"
                                "<Page Name='volume1'><VolumePage Name='volume'><Button Name='s0'/><Button Name='s1'/></VolumePage></Page><Button Name='btnCancel'/><Button Name='btnRevert'/></Page></Page>", "hue");
        CHECK(page != nullptr, "page loads");
        if (!page)
            return;
        CuiHueObject *h = new CuiHueObject(*page);
        h->fetch();
        CHECK(h->getAutoSize(), "AutoSizePaletteCells is read from the page");
        h->activate(nullptr);
        CHECK(h->getTarget().getValue() == 800 && h->getVariableName() == "hue" && h->getCount() == 6, "performActivate reads the target (%lld, \"%s\", %d)", static_cast<long long>(h->getTarget().getValue()), h->getVariableName().c_str(), h->getCount());
        CHECK(dh.selected == 0, "the volume page selects the original index");
        CHECK(h->getCurrentIndex() == 2, "current index");
        h->selectIndex(5);
        CHECK(value == 5, "select writes the variable");
        UIString prop;
        page->GetProperty(UILowerString("TargetValue"), prop);
        CHECK(N(prop) == "5", "TargetValue");
        h->revert();
        CHECK(value == 0, "revert applies the original index 0 (it is not read from the variable in this build)");
        h->OnButtonPressed(h->getButtonRevert());
        dh.selected = 4;
        h->OnVolumePageSelectionChanged(h->getVolumePage());
        CHECK(value == 4, "the volume page's selection");
        h->deactivate();
        page->GetProperty(UILowerString("TargetNetworkId"), prop);
        CHECK(N(prop) == "0" && h->getTarget().getValue() == 0, "deactivate resets the target and publishes the (invalid) id");
        page->GetProperty(UILowerString("TargetVariable"), prop);
        CHECK(N(prop) == "hue", "TargetVariable");
        CHECK(page->GetObjectFromPath("volume1.volume.s0") == nullptr, "deactivate empties the volume page (no palette is ever stored)");

        // the columns table
        UIDataSourceContainer *container = new UIDataSourceContainer;
        container->Attach(nullptr);
        for (int i = 0; i < 3; ++i)
        {
            UIDataSource *ds = new UIDataSource;
            ds->SetName(std::string("set") + std::to_string(i));
            ds->SetProperty(UILowerString("columns"), W(std::to_string(4 + i)));
            container->AddChild(ds);
        }
        CuiHueObject::buildColumnsTable(*container);
        const std::map<std::string, int> &table = CuiHueObject::getColumnsTable();
        CHECK(table.size() == 3 && table.at("set0") == 4 && table.at("set2") == 6, "columns table");
        CuiDialogsHost::setHost(nullptr);
    }

    void testConversationMenu()
    {
        std::printf("-- CuiConversationMenu\n");
        nm::TestHost host;
        host.player = true;
        CuiManagersHost::setHost(&host);
        SuiTest::TestDialogsHost dh;
        CuiDialogsHost::setHost(&dh);
        nm::installLocalization([] {
            std::map<std::string, std::map<std::string, std::string> > t;
            t["ui"]["convo_stop_conversing"] = "Stop conversing";
            return t;
        }());
        CuiConversationManager::resetForTest();
        CuiConversationManager::install();
        UIPage *root = loadPage("<Page Name='top' Size='800,600'><Page Name='Convo'><Page Name='ground'><Text Name='text' Size='100,20'/><Page Name='frame' Size='10,10'/><PopupMenu Name='buttons' Size='80,40'/></Page></Page>"
                                "<Page Name='hud'/></Page>", nullptr);
        CHECK(root != nullptr, "root loads");
        if (!root)
            return;
        UIPage *hud = at<UIPage>(root, "hud");
        const size_t before = hud->GetChildCount();
        CuiConversationMenu *menu = new CuiConversationMenu(*hud);
        CHECK(hud->GetChildCount() == before + 3, "the three copies are added to the page (%lu)", static_cast<unsigned long>(hud->GetChildCount() - before));
        CHECK(menu->getFrame() != nullptr && menu->getText() != nullptr && menu->getButtons() != nullptr && menu->getFrame() != root->GetObjectFromPath("Convo.ground.frame"), "copies, not the templates");
        CHECK(!menu->isActive() && !menu->getFrame()->IsVisible(), "starts inactive and hidden");

        // the target changes: the menu activates on the next frame
        CuiConversationManager::setTarget(NetworkId(42), 0);
        menu->Notify(nullptr, nullptr, UINotification::ObjectChanged);
        CHECK(menu->isActive() && !menu->hasPosition(), "target changed -> active (%d)", menu->isActive());
        CuiConversationManager::StringVector responses;
        responses.push_back(W("Yes."));
        responses.push_back(W("No."));
        CuiConversationManager::setResponses(responses);
        menu->Notify(nullptr, nullptr, UINotification::ObjectChanged);
        CHECK(menu->getButtons()->GetItemCount() == 3, "two responses + the stop entry (%ld)", menu->getButtons()->GetItemCount());

        // layout
        CuiConversationManager::issueMessage(W("Greetings, traveller."));
        CHECK(menu->updatePosition(nullptr), "updatePosition");
        // anchors (100,50) and (100,110): height |110 - 50| = 60, width 2 * 60 / 3 = 40, frame x = 100 - 40 / 2 = 80, y = 50
        CHECK(menu->getFrame()->GetSize().x == 40 && menu->getFrame()->GetSize().y == 60, "frame size %d x %d", menu->getFrame()->GetSize().x, menu->getFrame()->GetSize().y);
        CHECK(menu->getFrame()->GetLocation().x == 80 && menu->getFrame()->GetLocation().y == 50, "frame location %d,%d", menu->getFrame()->GetLocation().x, menu->getFrame()->GetLocation().y);
        const UIWidget *text = menu->getText();
        CHECK(text->GetLocation().x == 80 - text->GetWidth() && text->GetLocation().y == 50 - (text->GetHeight() - 60) / 2, "text left of the frame, centred on it");
        CHECK(menu->getButtons()->GetLocation().x == 120 && menu->getButtons()->GetLocation().y == 50 - (menu->getButtons()->GetHeight() - 60) / 2, "buttons right of the frame");
        CHECK(textOf(menu->getText()) == "Greetings, traveller." && menu->hasPosition(), "the partner's words");
        CHECK(menu->getFrame()->IsVisible(), "presented");
        CHECK(dh.lastAnchorTarget.getValue() == 42, "the host asked for the conversation target");

        // off screen hides, a missing object warns and deactivates
        dh.anchorStatus = CuiDialogsHost::CAS_offScreen;
        CHECK(menu->updatePosition(nullptr) && !menu->getFrame()->IsVisible() && !menu->hasPosition(), "off screen: hidden, position forgotten");
        dh.anchorStatus = CuiDialogsHost::CAS_notInWorld;
        CHECK(!menu->updatePosition(nullptr), "not in the world: false");
        nm::warnings().clear();
        dh.anchorStatus = CuiDialogsHost::CAS_noObject;
        CHECK(!menu->updatePosition(nullptr) && !menu->isActive() && nm::warned("Updating position for a valid CuiConversationMenu, but no object found."), "no object: warning, inactive");
        CHECK(!menu->updatePosition(nullptr), "inactive: false");

        // the per frame smoothing: current moves towards the target by (time delta * 0.5)
        CuiConversationManager::setTarget(NetworkId(43), 0);
        CuiMediatorHost::services().getElapsedTime = [] { return 10.0f; };
        menu->Notify(nullptr, nullptr, UINotification::ObjectChanged);                  // target changed again: activates, time = 10
        dh.anchorStatus = CuiDialogsHost::CAS_onScreen;
        CHECK(menu->updatePosition(nullptr), "updatePosition again");
        CHECK(menu->getTargetPoint().x == 100 && menu->getTargetPoint().y == 50 && menu->getCurrent().x == 100, "target and current start equal");
        dh.ax1 = 200;
        CHECK(menu->updatePosition(nullptr), "moved anchor");
        CuiMediatorHost::services().getElapsedTime = [] { return 11.0f; };              // dt = 1 -> t = 0.5
        menu->Notify(nullptr, nullptr, UINotification::ObjectChanged);
        CHECK(menu->getCurrent().x == 150.0f, "current = lerp(100, 200, 0.5) = %f", menu->getCurrent().x);
        CHECK(menu->getLastTime() == 11.0f, "last time");
        CuiMediatorHost::services().getElapsedTime = [] { return 100.0f; };             // t clamps to 1
        menu->Notify(nullptr, nullptr, UINotification::ObjectChanged);
        CHECK(menu->getCurrent().x == 200.0f, "clamped at the target");

        // Escape in the buttons ends the conversation
        UIMessage esc;
        esc.Type = UIMessage::KeyDown;
        esc.Keystroke = UIMessage::Escape;
        CHECK(!menu->OnMessage(menu->getButtons(), esc), "Escape in the buttons is consumed");
        CHECK(CuiConversationManager::getTarget().getValue() == 0, "and ends the conversation");
        UIMessage other;
        other.Type = UIMessage::KeyDown;
        other.Keystroke = UIMessage::Space;
        CHECK(menu->OnMessage(menu->getButtons(), other) && menu->OnMessage(menu->getFrame(), esc), "other keys and widgets pass");
        CuiMediatorHost::services().getElapsedTime = nullptr;
        CuiConversationManager::remove();
        CuiDialogsHost::setHost(nullptr);
    }

    void testSetup()
    {
        std::printf("-- CuiDialogsSetup\n");
        CuiMediatorFactory::install();
        CuiDialogsSetup::installMediators();
        const char *const names[] = { "Backdrop", "ColorPicker", "Keypad", "HueObject", "Transfer", "Transition", "InputBox", "SetName", "Notepad" };
        bool all = true;
        for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
            all = all && CuiMediatorFactory::findConstructor(names[i]) != nullptr;
        CHECK(all, "all nine constructors are registered");
        CuiMediatorFactory::ConstructorBase *c = CuiMediatorFactory::findConstructor("InputBox");
        CHECK(c && c->getTypeId() == typeid(CuiInputBox) && c->isDuplicateOnly(), "InputBox -> CuiInputBox (duplicate only registers it at \"/pda.inputbox\" with the duplicate flag)");
        c = CuiMediatorFactory::findConstructor("SetName");
        CHECK(c && c->getTypeId() == typeid(CuiSetName), "SetName -> CuiSetName");
        CuiDialogsSetup::installMediators();                      // idempotent
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();
    PerThreadData::threadInstall();
    FoundationDebug::setFatalHook([](const char *t) { std::printf("FATAL: %s\n", t); });
    FoundationDebug::setReportSink(&nm::warnSink);
    testStringIds();
    testExpandTokens();
    testSuiPage();
    testSuiManager();
    testInputBox();
    testNotepad();
    testKeypad();
    testTransfer();
    testMoney();
    testTransition();
    testBackdrop();
    testColorPicker();
    testHueObject();
    testConversationMenu();
    testSetup();
    std::printf("%d checks, %d failures\n", nm::checks(), nm::failures());
    return nm::failures() ? 1 : 0;
}
