// w9_09_screens_unit_test -- SwgCuiChatRooms, SwgCuiChatRoomsCreate / Who / Ban / Invite, SwgCuiChatWindowTabEditor and SwgCuiChatScreensSetup on pages built from text, with
// expectations derived by hand from the behaviour of the original client.  The room manager runs on the recording host of tests/cuiChatRooms; UITreeView (not
// implemented) is a stand-in.  No client install needed.
#include "ChatRoomTestSupport.h"
#include "ChatScreensTestSupport.h"
#include "CuiChatExternals.h"
#include "CuiMediatorFactory.h"
#include "SwgCuiChatRooms.h"
#include "SwgCuiChatRoomsBan.h"
#include "SwgCuiChatRoomsCreate.h"
#include "SwgCuiChatRoomsInvite.h"
#include "SwgCuiChatRoomsWho.h"
#include "SwgCuiChatScreensSetup.h"
#include "SwgCuiChatWindowTabEditor.h"
#include "SwgCuiCommandParserDefault.h"
#include "TestHarness.h"
#include "UIMessage.h"

using namespace ChatRoomTest;
using namespace ChatScreensTest;

namespace
{
    typedef CuiChatRoomManager M;

    ChatAvatarId av(const char *name)
    {
        ChatAvatarId a;
        a.game = "SWG";
        a.galaxy = "Bria";
        a.name = name;
        return a;
    }

    ChatRoomData room(uint32_t id, const char *path, const char *title, const ChatAvatarId &owner)
    {
        ChatRoomData d;
        d.roomId = id;
        d.path = path;
        d.title = wide(title);
        d.owner = owner;
        d.creator = owner;
        return d;
    }

    bool contains(const std::string &s, const std::string &part) { return s.find(part) != std::string::npos; }

    struct World
    {
        TestHost host;
        explicit World(bool enterAlpha = true)
        {
            M::resetForTest();
            M::setHost(&host);
            M::RoomDataVector rooms;
            ChatRoomData alpha = room(3, "SWG.Bria.Chat.alpha", "Alpha", host.self);
            rooms.push_back(room(1, "SWG.Bria.system", "", av("Owner")));
            rooms.push_back(alpha);
            rooms.push_back(room(4, "SWG.Bria.Chat.beta", "", av("Owner")));
            M::receiveRoomList(rooms);
            if (enterAlpha)
                M::receiveOnEnteredRoom(ChatOnEnteredRoom(host.self, 0, 3, 0));
            std::vector<ChatAvatarId> participants, invitees, moderators, banned;
            participants.push_back(host.self);
            participants.push_back(av("Bob"));
            invitees.push_back(av("Carol"));
            moderators.push_back(av("Bob"));
            M::receiveRoomQueryResults(ChatQueryRoomResults(participants, invitees, moderators, banned, 0, alpha));
            host.sent.clear();
        }
        ~World() { M::setHost(nullptr); M::resetForTest(); }
    };

    // ---------------------------------------------------------------------------------------------------------------------------------------------
    void testCreate()
    {
        std::printf("-- SwgCuiChatRoomsCreate\n");
        World w;
        UIPage *page = loadPage("<Page Name='top' Size='800,600'><Page Name='create' Size='300,200'><Data Name='CodeData'/>"
                                "<Button Name='buttonCancel'/><Button Name='buttonOk'/><Text Name='textPath'/><Textbox Name='textboxName'/><Textbox Name='textboxTitle'/>"
                                "<Checkbox Name='checkPrivate'/><Checkbox Name='checkModerated'/></Page></Page>", "create");
        CHECK(page != nullptr);
        equipWidgets(*page);
        SwgCuiChatRoomsCreate *c = new SwgCuiChatRoomsCreate(*page);
        c->fetch();

        c->setRootPath("SWG.Bria.Chat");
        CHECK_STR(narrow(UIString(c->getTextPath()->GetLocalText())).c_str(), "SWG.Bria.Chat");
        CHECK(c->getCheckPrivate()->IsChecked());
        CHECK(!c->getCheckModerated()->IsChecked());

        // the room name must be a plain word: nothing is sent for an empty one, a leading or doubled dot or a character that is no letter, digit or dot
        const char *const bad[] = { "", "   ", ".x", "a..b", "bad name", "x-y", "a/b" };
        for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i)
        {
            c->getTextboxName()->SetLocalText(W(bad[i]));
            c->ok();
        }
        CHECK(w.host.sent.empty());

        // a good name: the room is created below the root path; private (the default) means not public; the dialog closes (deactivate)
        c->getTextboxName()->SetLocalText(W("  newroom.sub  "));
        c->getTextboxTitle()->SetLocalText(W(" A title "));
        c->getCheckModerated()->SetChecked(true, false);
        c->ok();
        CHECK_EQ(w.host.sent.size(), static_cast<size_t>(1));
        if (!w.host.sent.empty())
        {
            const Sent &s = w.host.sent[0];
            CHECK_STR(s.type.c_str(), "ChatCreateRoom");
            CHECK_STR(s.text.c_str(), "SWG.Bria.Chat.newroom.sub");
            CHECK(s.flagB);                 // moderated
            CHECK(!s.flagA);                // public = not private
            CHECK_STR(narrow(s.message).c_str(), "A title");
        }

        // a public room
        w.host.sent.clear();
        c->setRootPath("SWG.Bria.Chat");
        c->getTextboxName()->SetLocalText(W("pub"));
        c->getCheckPrivate()->SetChecked(false, false);
        c->ok();
        CHECK_EQ(w.host.sent.size(), static_cast<size_t>(1));
        if (!w.host.sent.empty())
            CHECK(w.host.sent[0].flagA);
        c->release();
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------
    void testBanInvite()
    {
        std::printf("-- SwgCuiChatRoomsBan / Invite\n");
        World w;
        const char *const doc = "<Page Name='top' Size='800,600'>"
                                "<Page Name='pda' Size='800,600'>"
                                "<Page Name='chatroomBan' Size='200,100'><Data Name='CodeData'/><Button Name='buttonOk'/><Button Name='buttonCancel'/><Textbox Name='textbox'/><Text Name='textRoom'/></Page>"
                                "<Page Name='chatroomInvite' Size='200,100'><Data Name='CodeData'/><Button Name='buttonOk'/><Button Name='buttonCancel'/><Textbox Name='textbox'/><Text Name='textRoom'/></Page>"
                                "</Page><Page Name='ws' Size='800,600'/></Page>";
        UIPage *ws = loadPage(doc, "ws");
        CHECK(ws != nullptr);
        FakeWorkspace workspace;
        workspace.page = ws;

        // Ban: created into the workspace on first use, then reused; the avatar name is prefilled and the room's short path shown
        SwgCuiChatRoomsBan *ban = SwgCuiChatRoomsBan::getMediatorForRoom(workspace, 3, "Bob");
        CHECK(ban != nullptr);
        if (ban)
        {
            equipWidgets(*ws);
            CHECK_EQ(ban->getRoomId(), 3u);
            CHECK_STR(narrow(UIString(ban->getTextbox()->GetLocalText())).c_str(), "Bob");
            CHECK_STR(narrow(UIString(ban->getTextRoom()->GetLocalText())).c_str(), "alpha");
            CHECK_EQ(workspace.mediators.size(), static_cast<size_t>(1));
            CHECK(workspace.focuses >= 1);
            CHECK(SwgCuiChatRoomsBan::getMediatorForRoom(workspace, 3, "Carol") == ban);
            CHECK_EQ(workspace.mediators.size(), static_cast<size_t>(1));
            CHECK(SwgCuiChatRoomsBan::findMediatorForRoom(workspace, 3) == ban);
            CHECK(SwgCuiChatRoomsBan::findMediatorForRoom(workspace, 0) == ban);            // room 0 matches any
            CHECK(SwgCuiChatRoomsBan::findMediatorForRoom(workspace, 4) == nullptr);
            ban->getTextbox()->SetLocalText(W("Dave"));
            ban->OnButtonPressed(ban->getButtonOk());
            CHECK_EQ(w.host.sent.size(), static_cast<size_t>(1));
            if (!w.host.sent.empty())
            {
                CHECK_STR(w.host.sent[0].type.c_str(), "ChatBanAvatarFromRoom");
                CHECK_STR(w.host.sent[0].avatar.name.c_str(), "Dave");
                CHECK_STR(w.host.sent[0].text.c_str(), "SWG.Bria.Chat.alpha");
            }
        }

        // Invite: the same, with an empty name
        w.host.sent.clear();
        SwgCuiChatRoomsInvite *invite = SwgCuiChatRoomsInvite::getMediatorForRoom(workspace, 3);
        CHECK(invite != nullptr);
        if (invite)
        {
            equipWidgets(*ws);
            CHECK_EQ(invite->getRoomId(), 3u);
            CHECK(invite->getTextbox()->GetLocalText().empty());
            CHECK_STR(narrow(UIString(invite->getTextRoom()->GetLocalText())).c_str(), "alpha");
            // the 2005 window is reused whatever room it was last for
            SwgCuiChatRoomsInvite *again = SwgCuiChatRoomsInvite::getMediatorForRoom(workspace, 4);
            CHECK(again == invite);
            CHECK_EQ(invite->getRoomId(), 4u);
            CHECK_STR(narrow(UIString(invite->getTextRoom()->GetLocalText())).c_str(), "beta");
            invite->setRoomId(3);
            invite->getTextbox()->SetLocalText(W("Erin"));
            invite->OnButtonPressed(invite->getButtonOk());
            CHECK_EQ(w.host.sent.size(), static_cast<size_t>(1));
            if (!w.host.sent.empty())
            {
                CHECK_STR(w.host.sent[0].type.c_str(), "ChatInviteAvatarToRoom");
                CHECK_STR(w.host.sent[0].avatar.name.c_str(), "Erin");
            }
            // an unknown room clears the room text
            invite->setRoomId(99);
            CHECK(invite->getTextRoom()->GetLocalText().empty());
        }
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------
    void testWho()
    {
        std::printf("-- SwgCuiChatRoomsWho\n");
        World w;
        const char *const doc =
            "<Page Name='top' Size='800,600'><Page Name='who' Size='400,300'><Data Name='CodeData'/>"
            "<Button Name='buttonChatRoom'/><Button Name='buttonDeOp'/><Button Name='buttonInvite'/><Button Name='buttonKick'/><Button Name='buttonOk'/><Button Name='buttonOp'/>"
            "<Button Name='buttonUninvite'/><Button Name='buttonBan'/><Button Name='buttonUnban'/><Table Name='table'/>"
            "<Text Name='textName'/><Text Name='textCreator'/><Text Name='textModerated'/><Text Name='textOwner'/><Text Name='textPrivate'/><Text Name='textTitle'/>"
            "<ImageStyle Name='iconPresent'/><ImageStyle Name='iconInvited'/><ImageStyle Name='iconModerator'/><ImageStyle Name='iconBanned'/><ImageStyle Name='iconInvitedBanned'/>"
            "</Page></Page>";
        UIPage *page = loadPage(doc, "who");
        CHECK(page != nullptr);
        equipWidgets(*page);
        SwgCuiChatRoomsWho *who = new SwgCuiChatRoomsWho(*page);
        who->fetch();
        CHECK_EQ(SwgCuiChatRoomsWho::getMediatorCount(), static_cast<size_t>(1));
        CHECK(SwgCuiChatRoomsWho::getMediatorForRoom(0) == who);
        who->setRoomId(3);
        CHECK(SwgCuiChatRoomsWho::getMediatorForRoom(3) == who);

        // the info texts
        who->resetInfo();
        CHECK_STR(narrow(UIString(who->getTextName()->GetLocalText())).c_str(), "SWG.Bria.Chat.alpha");
        CHECK_STR(narrow(UIString(who->getTextTitle()->GetLocalText())).c_str(), "Alpha");
        CHECK_STR(narrow(UIString(who->getTextCreator()->GetLocalText())).c_str(), "Tester");
        CHECK_STR(narrow(UIString(who->getTextOwner()->GetLocalText())).c_str(), "Tester");         // the owner field shows the creator
        CHECK_STR(narrow(UIString(who->getTextPrivate()->GetLocalText())).c_str(), "<no>");
        CHECK_STR(narrow(UIString(who->getTextModerated()->GetLocalText())).c_str(), "<no>");

        // the table: Bob (present, moderator), Carol (invited), Tester (present) sorted by name
        who->resetTable();
        UITableModelDefault *model = dynamic_cast<UITableModelDefault *>(who->getTable()->GetTableModel());
        CHECK(model != nullptr);
        if (model)
        {
            UIString v;
            CHECK(model->GetValueAtText(0, 0, v) && N(v) == "Bob");
            CHECK(model->GetValueAtText(1, 0, v) && N(v) == "Carol");
            CHECK(model->GetValueAtText(2, 0, v) && N(v) == "Tester");
            CHECK(!model->GetValueAtText(3, 0, v));
            // the icon cells (columns 1 present, 2 invited, 3 moderator): Bob is present and a moderator, Carol is invited only
            auto cell = [model](int row, int col) { UIString s; UIData *d = model->GetCellDataLogical(row, col); if (d) d->GetProperty(UITableModelDefault::DataProperties::Value, s); return s; };
            CHECK(!cell(0, 1).empty() && cell(0, 2).empty() && !cell(0, 3).empty());
            CHECK(cell(1, 1).empty() && !cell(1, 2).empty() && cell(1, 3).empty());
            CHECK(cell(0, 1) == who->getPathIconPresent() && cell(0, 3) == who->getPathIconModerator() && cell(1, 2) == who->getPathIconInvited());
        }

        // the buttons: the player owns the room, so every action is available; with Carol (invited, not a member) selected: op, uninvite, ban
        who->getTable()->SelectRow(1);
        who->OnGenericSelectionChanged(who->getTable());
        CHECK(who->getButtonInvite()->IsVisible());
        CHECK(who->getButtonOp()->IsVisible());
        CHECK(!who->getButtonDeOp()->IsVisible());
        CHECK(!who->getButtonKick()->IsVisible());
        CHECK(who->getButtonUninvite()->IsVisible());
        CHECK(who->getButtonBan()->IsVisible());
        CHECK(!who->getButtonUnban()->IsVisible());
        // Bob (member and moderator): deop, kick, ban
        who->getTable()->SelectRow(0);
        who->OnGenericSelectionChanged(who->getTable());
        CHECK(who->getButtonDeOp()->IsVisible());
        CHECK(!who->getButtonOp()->IsVisible());
        CHECK(who->getButtonKick()->IsVisible());
        CHECK(!who->getButtonUninvite()->IsVisible());

        // pressing Op / Kick acts on the selected avatar
        w.host.sent.clear();
        who->OnButtonPressed(who->getButtonDeOp());
        CHECK(!w.host.sent.empty() && w.host.sent.back().type == "ChatRemoveModeratorFromRoom");
        w.host.sent.clear();
        who->OnButtonPressed(who->getButtonKick());
        CHECK(!w.host.sent.empty() && w.host.sent.back().type == "ChatRemoveAvatarFromRoom");
        w.host.sent.clear();
        who->getTable()->SelectRow(1);
        who->OnButtonPressed(who->getButtonUninvite());
        CHECK(!w.host.sent.empty() && w.host.sent.back().type == "ChatUninviteFromRoom");

        // the room is modified: the table is rebuilt (the selection follows the name)
        who->getTable()->SelectRow(2);
        who->onRoomModified(3);
        CHECK_EQ(who->getTable()->GetLastSelectedRow(), 2L);
        // no selected name to follow: the original starts the new row at 0 (mov [ebp-0x20], 0), so row 0 is selected
        who->getTable()->SelectRow(-1);
        who->onRoomModified(3);
        CHECK_EQ(who->getTable()->GetLastSelectedRow(), 0L);
        who->release();
        CHECK_EQ(SwgCuiChatRoomsWho::getMediatorCount(), static_cast<size_t>(1));      // collected by CuiMediator::garbageCollect once the owner list runs
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------
    void testRooms()
    {
        std::printf("-- SwgCuiChatRooms\n");
        World w;
        TestTreeHost host;
        SwgCuiChatRoomsHost::set(&host);
        const char *const doc =
            "<Page Name='top' Size='800,600'><Page Name='rooms' Size='400,300'><Data Name='CodeData' iconJoined='/icons.joined'/>"
            "<Button Name='buttonJoin'/><Button Name='buttonLeave'/><Button Name='buttonRefresh'/><Button Name='buttonDone'/><Button Name='buttonCreate'/><Button Name='buttonDelete'/>"
            "<Button Name='buttonWho'/><Text Name='textPath'/><Text Name='textTitle'/><Text Name='textCreator'/><Text Name='textOwner'/><Text Name='textMembers'/>"
            "<TreeView Name='tree'/><Sliderbar Name='slider'/></Page></Page>";
        UIPage *page = loadPage(doc, "rooms");
        CHECK(page != nullptr);
        equipWidgets(*page);
        SwgCuiChatRooms *rooms = new SwgCuiChatRooms(*page);
        rooms->fetch();
        TestTree *tree = dynamic_cast<TestTree *>(rooms->getTree());
        CHECK(tree != nullptr);
        CHECK_STR(narrow(rooms->getIconJoinPath()).c_str(), "/icons.joined");

        // updateTree: the tree below the player's game code: Chat (alpha, beta) and, ignored, the system room; planet rooms are left out too
        rooms->updateTree();
        UIDataSourceContainer *root = tree->container;
        UIBaseObject::UIObjectList kids;
        root->GetChildren(kids);
        CHECK_EQ(kids.size(), static_cast<size_t>(1));             // "Bria"
        if (!kids.empty())
        {
            UIBaseObject *bria = kids.front();
            CHECK_STR(bria->GetName().c_str(), "bria");
            UIBaseObject::UIObjectList l2;
            bria->GetChildren(l2);
            CHECK_EQ(l2.size(), static_cast<size_t>(1));           // "chat" (the system room is not listed)
            if (!l2.empty())
            {
                UIBaseObject::UIObjectList l3;
                l2.front()->GetChildren(l3);
                CHECK_EQ(l3.size(), static_cast<size_t>(2));       // alpha, beta
                UIString text;
                CHECK(l3.front()->GetProperty(UILowerString("LocalText"), text) && N(text) == "alpha - Alpha");
                int colorIndex = 0;
                CHECK(l3.front()->GetPropertyInteger(UILowerString("ColorIndex"), colorIndex) && colorIndex == 1);          // owned by the player
                UIString icon;
                CHECK(l3.front()->GetProperty(UILowerString("Icon"), icon) && N(icon) == "/icons.joined");                   // entered
                CHECK(!l3.back()->GetProperty(UILowerString("Icon"), icon));
                // select alpha: the tree row nodes are alpha under chat under bria
                tree->rows.assign(1, l3.front());
                tree->selectedRow = 0;
                const CuiChatRoomDataNode *sel = rooms->getSelectedChatRoom();
                CHECK(sel != nullptr && sel->data.roomId == 3);
                rooms->updateText();
                CHECK_STR(narrow(UIString(rooms->getTextPath()->GetLocalText())).c_str(), "SWG.Bria.Chat.alpha");
                CHECK_STR(narrow(UIString(rooms->getTextCreator()->GetLocalText())).c_str(), "Tester");
                CHECK(!rooms->getTextOwner()->IsVisible());                // owner == creator
                CHECK_STR(narrow(UIString(rooms->getTextMembers()->GetLocalText())).c_str(), "Bob\nTester\n");
                rooms->updateButtons();
                CHECK(!rooms->getButtonJoin()->IsEnabled());               // entered
                CHECK(rooms->getButtonLeave()->IsEnabled());
                CHECK(rooms->getButtonDelete()->IsEnabled());              // the player owns it
                CHECK(rooms->getButtonCreate()->IsEnabled());
                CHECK(rooms->getButtonWho()->IsEnabled());
                // beta: not entered, owned by someone else
                tree->rows.assign(1, l3.back());
                rooms->updateText();
                rooms->updateButtons();
                CHECK(rooms->getButtonJoin()->IsEnabled());
                CHECK(!rooms->getButtonLeave()->IsEnabled());
                CHECK(!rooms->getButtonDelete()->IsEnabled());
                CHECK(!rooms->getButtonWho()->IsEnabled());
                // join sends the enter request
                w.host.sent.clear();
                rooms->OnButtonPressed(rooms->getButtonJoin());
                CHECK(!w.host.sent.empty() && w.host.sent.back().type == "ChatEnterRoomById" && w.host.sent.back().roomId == 4);
                // who goes to the action manager
                tree->rows.assign(1, l3.front());
                rooms->OnButtonPressed(rooms->getButtonWho());
                CHECK(!host.actions.empty() && host.actions.back() == "chatRoomWho(3)");
                // leave an entered room
                w.host.sent.clear();
                rooms->OnButtonPressed(rooms->getButtonLeave());
                CHECK(!w.host.sent.empty() && w.host.sent.back().type == "ChatRemoveAvatarFromRoom");
                // delete asks first: the room is remembered, nothing is destroyed yet; confirmed it is
                w.host.sent.clear();
                rooms->OnButtonPressed(rooms->getButtonDelete());
                CHECK_EQ(rooms->getRoomIdToDestroy(), 3u);
                CHECK(w.host.sent.empty());
                rooms->destroy(3, true);
                CHECK(!w.host.sent.empty() && w.host.sent.back().type == "ChatDestroyRoom");
            }
        }

        // no selection: everything is disabled
        tree->rows.clear();
        tree->selectedRow = -1;
        rooms->updateButtons();
        CHECK(!rooms->getButtonJoin()->IsEnabled() && !rooms->getButtonLeave()->IsEnabled() && !rooms->getButtonCreate()->IsEnabled());

        // refresh
        w.host.sent.clear();
        rooms->OnButtonPressed(rooms->getButtonRefresh());
        CHECK(!w.host.sent.empty() && w.host.sent.back().type == "ChatRequestRoomList");

        // "all rooms changed" rebuilds the tree and shows the refresh button again.  (A single room update looks the node up by its full path below the game code root, as the
        // binary does -- the path starts with the game code, so the lookup warns "room does not exist in the data tree" and leaves the tree alone.)
        const int before = tree->setCalls;
        rooms->getButtonRefresh()->SetVisible(false);
        rooms->onRoomsModified(0);
        CHECK(tree->setCalls > before);
        CHECK(rooms->getButtonRefresh()->IsVisible());
        rooms->release();
        SwgCuiChatRoomsHost::set(nullptr);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------
    void testTabEditor()
    {
        std::printf("-- SwgCuiChatWindow::TabEditor\n");
        // no room is entered: the chat room channel ids localize through the string tables (no LocalizationManager in this test)
        World w(false);
        const char *const doc =
            "<Page Name='top' Size='800,600'><Page Name='tab' Size='400,300'><Data Name='CodeData'/>"
            "<Button Name='buttonOk'/><Button Name='buttonCancel'/><Button Name='buttonAdd'/><Button Name='buttonRemove'/><Button Name='buttonJoin'/><Button Name='buttonDefault'/>"
            "<List Name='listAvailable'/><List Name='listCurrent'/><Text Name='textDefault'/><Textbox Name='textboxSetName'/></Page></Page>";
        UIPage *page = loadPage(doc, "tab");
        CHECK(page != nullptr);
        equipWidgets(*page);
        TabEditorChatHost chatHost(CuiChatHost::get());
        CuiChatHost::set(&chatHost);
        SwgCuiChatWindowTabEditor *editor = new SwgCuiChatWindowTabEditor(*page);
        editor->fetch();

        // a tab that shows the spatial channel only
        SwgCuiChatWindow::Tab tab;
        tab.addChannel(SwgCuiChatWindow::ChannelId(SwgCuiChatWindow::CT_spatial));
        tab.setTabId(7);
        editor->setTab(tab);
        CHECK_EQ(editor->getTabId(), 7);
        CHECK_EQ(editor->getListCurrent()->GetRowCount(), 1);
        // the available list: the other fixed channels (every type after chatRoom that the tab lacks); no room is entered
        const int fixedChannels = static_cast<int>(SwgCuiChatWindow::CT_numTypes) - static_cast<int>(SwgCuiChatWindow::CT_chatRoom) - 1;
        CHECK_EQ(editor->getListAvailable()->GetRowCount(), fixedChannels - 1);
        // the row of the spatial channel: its display name (the string id localized by the stand-in host) and its channel name / type
        const UIData *row = editor->getListCurrent()->GetDataAtRow(0);
        CHECK(row != nullptr);
        if (row)
        {
            UIString text;
            CHECK(row->GetProperty(UIList::DataProperties::TEXT, text) && N(text) == "ch:chat_channelid_spatial");
            std::string channelName;
            CHECK(row->GetPropertyNarrow(UILowerString("ChannelName"), channelName) && channelName == "spatial");
            int type = 0;
            CHECK(row->GetPropertyInteger(UILowerString("ChannelType"), type) && type == static_cast<int>(SwgCuiChatWindow::CT_spatial));
        }

        // selecting a row on one side clears the other; Add / Remove follow the selection
        editor->getListAvailable()->SelectRow(0);
        editor->OnGenericSelectionChanged(editor->getListAvailable());
        CHECK(editor->getButtonAdd()->IsEnabled());
        CHECK(!editor->getButtonRemove()->IsEnabled());
        editor->OnButtonPressed(editor->getButtonAdd());
        CHECK_EQ(editor->getTab().getChannelSet().size(), static_cast<size_t>(2));
        CHECK_EQ(editor->getListCurrent()->GetRowCount(), 2);
        CHECK_EQ(editor->getListAvailable()->GetRowCount(), fixedChannels - 2);

        // remove, default and rename; OK publishes the tab through ChangeCompleted
        editor->getListCurrent()->SelectRow(0);
        editor->OnGenericSelectionChanged(editor->getListCurrent());
        CHECK(editor->getButtonRemove()->IsEnabled());
        editor->OnButtonPressed(editor->getButtonDefault());
        CHECK(!editor->getTextDefault()->GetLocalText().empty());
        struct Probe : public MessageDispatch::Transceiver<const SwgCuiChatWindowTabEditor::Tab &, SwgCuiChatWindowTabEditor::Messages::ChangeCompleted>
        {
            Probe() { listenForAny(); }
            void receiveMessage(const SwgCuiChatWindowTabEditor::Tab &t) override { ++count; name = N(t.getUserAssignedName()); id = t.getTabId(); }
            int count = 0;
            std::string name;
            int id = 0;
        } probe;
        editor->getTextboxSetName()->SetLocalText(W("My tab"));
        editor->OnButtonPressed(editor->getButtonOk());
        CHECK_EQ(probe.count, 1);
        CHECK_STR(probe.name.c_str(), "My tab");
        CHECK_EQ(probe.id, 7);

        // a double click on a row moves it
        editor->getListCurrent()->SelectRow(0);
        const size_t channels = editor->getTab().getChannelSet().size();
        UIMessage dbl;
        dbl.Type = UIMessage::LeftMouseDoubleClick;
        CHECK(!editor->OnMessage(editor->getListCurrent(), dbl));
        CHECK_EQ(editor->getTab().getChannelSet().size(), channels - 1);
        UIMessage other;
        other.Type = UIMessage::MouseMove;
        CHECK(editor->OnMessage(editor->getListCurrent(), other));
        editor->release();
        CuiMediator::garbageCollect(true);
        CuiChatHost::set(nullptr);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------
    void testSetup()
    {
        std::printf("-- SwgCuiChatScreensSetup\n");
        SwgCuiCommandParserDefault::resetHost();
        SwgCuiChatScreensSetup::resetForTests();
        SwgCuiChatScreensSetup::resetParserHookForTests();
        SwgCuiChatScreensSetup::installParserHooks();
        CHECK(static_cast<bool>(SwgCuiCommandParserDefault::host().createSubParsers));
        const std::vector<CommandParser *> parsers = SwgCuiCommandParserDefault::host().createSubParsers();
        CHECK_EQ(parsers.size(), static_cast<size_t>(2));
        if (parsers.size() == 2)
        {
            CHECK_STR(narrow(parsers[0]->getCmd()).c_str(), "chatRoom");
            CHECK_STR(narrow(parsers[1]->getCmd()).c_str(), "ui");
        }
        for (size_t i = 0; i < parsers.size(); ++i)
            delete parsers[i];
        // idempotent
        SwgCuiChatScreensSetup::installParserHooks();
        const std::vector<CommandParser *> again = SwgCuiCommandParserDefault::host().createSubParsers();
        CHECK_EQ(again.size(), static_cast<size_t>(2));
        for (size_t i = 0; i < again.size(); ++i)
            delete again[i];
        SwgCuiCommandParserDefault::resetHost();
        SwgCuiChatScreensSetup::resetForTests();
        SwgCuiChatScreensSetup::resetParserHookForTests();
    }
}

int main()
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    CuiChatExternals::resetUnimplementedLog();
    testCreate();
    testBanInvite();
    testWho();
    testRooms();
    testTabEditor();
    testSetup();
    std::printf("w9_09_screens_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
