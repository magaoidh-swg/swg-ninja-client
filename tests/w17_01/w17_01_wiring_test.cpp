// w17_01_wiring_test.cpp -- the start-up wiring.  Every group asserts that a manager, host or hook is driven, installed or bound by the start-up
// (no "UNIMPLEMENTED" line, no manager that is never called), that it reaches the function that implements it, and that the
// function is the right one.  Nothing here is compared against the code under test: the expectations are derived by hand.
//   1. SetupClientGame::bindWiringSeams     flora collision, the terrain surface properties fetch, the glow line of sight, CollisionWorld::objectWarped
//   2. GroundScene manager updates          CommunityManager::alter / MatchMakingManager::alter / AwayFromKeyBoardManager::alter and
//                                           PlaybackScriptManager::update are called by the scene's update
//   3. AwayFromKeyBoardManager              the production host + install (three registered user options), the input touch, PlayerObject::toggle
//   4. the mediator host bindings           reportObjectOutOfRange, textbox select all, popup menu pop, mouse lock release, command acquired message, the macro host (execute),
//                                           the chat window as Game's chat output
//   5. CuiIoWin                             the reticle dead zone machine option and the pointer toggled action
//   6. GroundHudBindings                    the install argument of the game, the pointer toggled action reaches the action manager, the NPC
//                                           conversation menu factory
//   7. GroundSceneReceiver                  NewbieTutorialRequest is decoded and handed to the scene
//   8. SwgCuiCoreBindings / CuiCombatBindings   resetChatRooms and the fly text hide list
#include "TestHarness.h"
#include "CrashTrace.h"

#include "AwayFromKeyBoardManager.h"
#include "CuiIconManager.h"
#include "SwgCuiCharacterHost.h"
#include "UIImageStyle.h"
#include "ClientEffectMessages.h"
#include "ClientMacroManager.h"
#include "ClientObjectExternals.h"
#include "ClientPlayerObjectTemplate.h"
#include "CollisionProperty.h"
#include "CommandCppFuncs.h"
#include "CommunityManager.h"
#include "ConfigFile.h"
#include "Crc.h"
#include "CreatureBuildingInstall.h"
#include "CuiActionManager.h"
#include "CuiChatBubbleManager.h"
#include "CuiCombatBindings.h"
#include "CuiIoWin.h"
#include "CuiMediatorHost.h"
#include "CuiMessageQueueManager.h"
#include "CuiSystemMessageManager.h"
#include "CuiWorkspace.h"
#include "Fatal.h"
#include "FlyTextRenderer.h"
#include "Game.h"
#include "GameMessageEnvelope.h"
#include "GameMessages.h"
#include "GlowAppearance.h"
#include "GroundHudBindings.h"
#include "GroundScene.h"
#include "GroundSceneMessages.h"
#include "GroundSceneReceiver.h"
#include "LocalMachineOptionManager.h"
#include "LocalizationManager.h"
#include "MatchMakingManager.h"
#include "MemoryBlockManager.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "OptionManager.h"
#include "PerThreadData.h"
#include "PlaybackScriptManager.h"
#include "PlayerObject.h"
#include "ProceduralTerrainAppearance.h"
#include "ProceduralTerrainAppearanceTemplate.h"
#include "ScreenHostsInternal.h"
#include "ServiceHost.h"
#include "SetupClientGame.h"
#include "SwgCuiChatWindowTypes.h"
#include "SwgCuiCoreBindings.h"
#include "SwgCuiCoreHost.h"
#include "SwgCuiGroundRadarHost.h"
#include "CuiObjectTextManager.h"
#include "HudTargeting.h"
#include "SwgCuiHud.h"
#include "SwgCuiHudGround.h"
#include "UIData.h"
#include "UIImage.h"
#include "SwgCuiHudServices.h"
#include "SwgCuiToolbarHost.h"
#include "Transform.h"
#include "UIManager.h"
#include "UIMenuContext.h"
#include "UIPage.h"
#include "UIPopupMenu.h"
#include "UICheckbox.h"
#include "UIFontCharacter.h"
#include "UILowerString.h"
#include "UITextStyle.h"
#include "UITextbox.h"
#include "UITextboxStyle.h"
#include "UnicodeUtils.h"
#include "AbstractFile.h"
#include "Callback.h"
#include "Emitter.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace
{
    struct NullFileFactory : AbstractFileFactory
    {
        AbstractFile *createFile(const char *, const char *) override { return 0; }
    };

    std::string N(const Unicode::String &s) { return Unicode::wideToNarrow(s); }
    // progress marker for a crash (W17_01_VERBOSE=1)
    void step(const char *what) { if (std::getenv("W17_01_VERBOSE")) std::printf("   . %s\n", what); }

    // a 12 pixel high synthetic font (the metrics of tests/ui/ui_controls_test.cpp): enough for a text box to measure its text
    bool setProp(UIBaseObject &o, const char *name, const char *value) { return o.SetProperty(UILowerString(name), Unicode::narrowToWide(value)); }
    UITextStyle *makeFont()
    {
        UITextStyle *font = new UITextStyle;
        font->SetName("fnt");
        setProp(*font, "Leading", "12");
        for (int c = 32; c < 127; ++c)
        {
            UIFontCharacter *g = new UIFontCharacter;
            g->SetName("g" + std::to_string(c));
            setProp(*g, "Code", std::to_string(c).c_str());
            setProp(*g, "Advance", std::to_string(5 + (c * 7) % 6).c_str());
            setProp(*g, "SourceRect", "0,0,5,12");
            g->Attach(nullptr);
            font->AddChild(g);
        }
        font->Attach(nullptr);
        return font;
    }

    // ---- 1. the seams ------------------------------------------------------------------------------------------------------------------------------------------
    void testBindWiringSeams()
    {
        std::printf("-- SetupClientGame::bindWiringSeams\n");
        CHECK(ProceduralTerrainAppearance::getAttachFloraCollisionFunction() == nullptr);
        CHECK(TerrainShaderGroup::getFetchObjectTemplateFunction() == nullptr);
        CHECK(GlowAppearance::getLineOfSightFunction() == nullptr);
        void (*const warpedBefore)(Object &) = GroundSceneExternals::hooks().collisionWorldObjectWarped;

        SetupClientGame::bindWiringSeams();

        CHECK(TerrainShaderGroup::getFetchObjectTemplateFunction() != nullptr);
        CHECK(GlowAppearance::getLineOfSightFunction() != nullptr);
        CHECK(GroundSceneExternals::hooks().collisionWorldObjectWarped != nullptr && GroundSceneExternals::hooks().collisionWorldObjectWarped != warpedBefore);

        // a flora object gets a CollisionProperty with the flora flag (+0x79); the trees and boulders then block the player and the cameras
        ProceduralTerrainAppearance::AttachFloraCollisionFunction attach = ProceduralTerrainAppearance::getAttachFloraCollisionFunction();
        CHECK(attach != nullptr);
        if (attach)
        {
            Object tree;
            CHECK(tree.getCollisionProperty() == nullptr);
            attach(tree);
            CHECK(tree.getCollisionProperty() != nullptr);
            CHECK(tree.getCollisionProperty() && tree.getCollisionProperty()->isFlora());
        }
    }

    // ---- 2. the scene's manager updates -------------------------------------------------------------------------------------------------------------------------
    class CountingAwayHost : public AwayFromKeyBoardManager::Host
    {
    public:
        CountingAwayHost() : seconds(0) {}
        virtual uint32_t getSystemSeconds() { ++seconds; return 1000; }
        virtual bool hasPlayerObject() { return false; }
        virtual bool isPlayerAwayFromKeyBoard() { return false; }
        virtual void togglePlayerAwayFromKeyBoard() {}
        virtual Unicode::String localize(const StringId &) { return Unicode::String(); }
        virtual void sendSystemMessage(const Unicode::String &) {}
        int seconds;
    };

    class CountingMatchHost : public MatchMakingManager::Host
    {
    public:
        virtual void *getPlayer() { return nullptr; }
        virtual bool getConstPlayerMatchMakingId(MatchMakingId &) { return false; }
        virtual int getNumberOfTangibleObjects() { return 0; }
        virtual void *getTangibleObject(int) { return nullptr; }
        virtual bool getCreatureInfo(void *, MatchMakingManager::CreatureInfo &) { return false; }
        virtual bool objectExists(const NetworkId &) { return false; }
        virtual bool getClientObjectName(const NetworkId &, Unicode::String &) { return false; }
        virtual Unicode::String process(const StringId &, const CuiStringVariablesData &) { return Unicode::String(); }
        virtual uint32_t getSystemSeconds() { return 0; }
    };

    class CountingCommunityHost : public CommunityManager::Host
    {
    public:
        CountingCommunityHost() : playerPathReads(0) {}
        virtual bool getPlayerPath(std::string &, std::string &, Unicode::String &, NetworkId &) { ++playerPathReads; return false; }
        virtual bool playerIsLastPlayer() { return false; }
        virtual void enqueueCommand(uint32_t, const NetworkId &, const Unicode::String &) {}
        virtual bool getPlayerId(NetworkId &) { return false; }
        virtual void sendNetworkMessage(const GameNetworkMessage &, bool) {}
        int playerPathReads;
    };

    void testSceneManagerUpdates()
    {
        std::printf("-- GroundScene::alter drives CommunityManager / MatchMakingManager / AwayFromKeyBoardManager / PlaybackScriptManager\n");
        CountingAwayHost away;
        CountingMatchHost match;
        CountingCommunityHost community;

        // nothing installed: the update leaves everything alone
        AwayFromKeyBoardManager::resetForTest();
        AwayFromKeyBoardManager::setHost(&away);
        MatchMakingManager::resetForTest();
        GroundScene::alterGameManagers(0.25f);
        CHECK_EQ(away.seconds, 0);

        // AwayFromKeyBoardManager::alter reads the clock (the first call stores the touch time)
        AwayFromKeyBoardManager::install();
        CHECK(AwayFromKeyBoardManager::isInstalled());
        GroundScene::alterGameManagers(0.25f);
        CHECK(away.seconds >= 1);

        // MatchMakingManager::alter counts down its cleaner timer
        MatchMakingManager::setHost(&match);
        const std::string timersBefore = MatchMakingManager::getTimersForTest();
        GroundScene::alterGameManagers(0.25f);
        CHECK(MatchMakingManager::getTimersForTest() != timersBefore);

        // CommunityManager::alter asks the host whether the player is known (isPlayerInfoValid)
        CommunityManager::setHost(&community);
        CommunityManager::install();
        CHECK(CommunityManager::isInstalled());
        GroundScene::alterGameManagers(0.25f);
        CHECK(community.playerPathReads >= 1);

        CommunityManager::remove();
        CommunityManager::setHost(nullptr);
        MatchMakingManager::setHost(nullptr);
        AwayFromKeyBoardManager::resetForTest();
        AwayFromKeyBoardManager::setHost(nullptr);

        // PlaybackScriptManager::update (once per frame; without the call no playback script advances)
        const unsigned long updates = PlaybackScriptManager::getUpdateCount();
        GroundScene::alterPlaybackScripts(0.1f);
        GroundScene::alterPlaybackScripts(0.1f);
        CHECK_EQ(PlaybackScriptManager::getUpdateCount(), updates + 2);
    }

    // ---- 3. AwayFromKeyBoardManager -----------------------------------------------------------------------------------------------------------------------------
    int g_enqueued = 0;
    uint32_t g_enqueuedCrc = 0;
    NetworkId g_enqueuedTarget(5);
    Unicode::String g_enqueuedParams;
    void recordEnqueue(uint32_t crc, const NetworkId &target, const Unicode::String &params)
    {
        ++g_enqueued;
        g_enqueuedCrc = crc;
        g_enqueuedTarget = target;
        g_enqueuedParams = params;
    }
    bool alwaysLocal(const PlayerObject &) { return true; }
    int g_installArgument = 0;
    int installArgument() { return g_installArgument; }

    void testAwayFromKeyBoard()
    {
        std::printf("-- AwayFromKeyBoardManager: production host + install, the input touch, PlayerObject::toggleAwayFromKeyBoard\n");
        AwayFromKeyBoardManager::resetForTest();
        OptionManager *const user = CurrentUserOptionManager::getManager();
        CHECK(user != nullptr);
        const size_t optionsBefore = user ? user->getNumberOfRegisteredOptions() : 0;
        CuiIoWin::services().touchAwayFromKeyboard = nullptr;

        ScreenHostsInternal::installAwayFromKeyBoardManager();
        CHECK(AwayFromKeyBoardManager::isInstalled());
        // AwayFromKeyBoardAuto, AwayFromKeyBoardResponseMessage, AwayFromKeyBoardMinutes ([ClientGame])
        CHECK_EQ(user ? user->getNumberOfRegisteredOptions() : 0, optionsBefore + 3);
        CHECK(static_cast<bool>(CuiIoWin::services().touchAwayFromKeyboard));
        CuiIoWin::services().touchAwayFromKeyboard();                      // AwayFromKeyBoardManager::touch: no player, nothing to toggle
        CHECK(!AwayFromKeyBoardManager::isAwayFromKeyBoard());

        // PlayerObject: bit 7 of the matchmaking bits; the toggle enqueues "toggleAwayFromKeyBoard" for the local player while the install argument is 0
        ClientObjectExternals::resetHooks();
        CreatureBuildingInstall::installCreatureBuilding();
        ClientObjectExternals::hooks().enqueueCommand = &recordEnqueue;
        PlayerObject::hooks().isLocalPlayerObject = &alwaysLocal;
        PlayerObject::hooks().getGameInstallArgument = &installArgument;
        ClientPlayerObjectTemplate *const t = new ClientPlayerObjectTemplate("object/player/shared_player.iff");
        PlayerObject *const player = dynamic_cast<PlayerObject *>(t->createObject());
        CHECK(player != nullptr);
        if (player)
        {
            CHECK(!player->isAwayFromKeyBoard());
            g_enqueued = 0;
            g_installArgument = 0;
            player->toggleAwayFromKeyBoard();
            CHECK_EQ(g_enqueued, 1);
            CHECK(g_enqueuedCrc == Crc::normalizeAndCalculate("toggleAwayFromKeyBoard"));
            CHECK(!g_enqueuedTarget.isValid());
            CHECK(g_enqueuedParams.empty());
            g_installArgument = 1;                                          // != 0: the single player / test game sends nothing
            player->toggleAwayFromKeyBoard();
            CHECK_EQ(g_enqueued, 1);
            g_installArgument = 0;
            PlayerObject::hooks().isLocalPlayerObject = [](const PlayerObject &) { return false; };   // another player's object never sends
            player->toggleAwayFromKeyBoard();
            CHECK_EQ(g_enqueued, 1);
            delete player;
        }
        delete t;
        PlayerObject::hooks().isLocalPlayerObject = nullptr;
        PlayerObject::hooks().getGameInstallArgument = nullptr;
        AwayFromKeyBoardManager::resetForTest();
        AwayFromKeyBoardManager::setHost(nullptr);
    }

    // ---- 4. the mediator host bindings --------------------------------------------------------------------------------------------------------------------------
    struct SystemSink
    {
        MessageDispatch::Callback callback;
        std::vector<CuiSystemMessageManagerData> got;
        SystemSink() { callback.connect(*this, &SystemSink::on, static_cast<CuiSystemMessageManager::Messages::Received *>(nullptr)); }
        ~SystemSink() { callback.disconnect(*this, &SystemSink::on, static_cast<CuiSystemMessageManager::Messages::Received *>(nullptr)); }
        void on(const CuiSystemMessageManagerData &d) { got.push_back(d); }
    };

    std::vector<std::string> g_commandRequests;
    struct RequestReceiver
    {
        void onRequest(std::pair<const std::string, bool> &request) { g_commandRequests.push_back(request.first); }
    };

    struct CountingAction : public CuiAction
    {
        CountingAction() : performed(0), last() {}
        virtual bool performAction(const std::string &id, const Unicode::String &params) const
        {
            CountingAction *const self = const_cast<CountingAction *>(this);
            ++self->performed;
            self->last = id + "@" + Unicode::wideToNarrow(params);
            return true;
        }
        int performed;
        std::string last;
    };

    class MinePane : public SwgCuiChatWindow::TabPane
    {
    public:
        MinePane() : count(0), activeIndex(0) {}
        virtual int getTabCount() const { return count; }
        virtual int getActiveTabIndex() const { return activeIndex; }
        virtual void setActiveTab(int index) { activeIndex = index; }
        virtual void tabAdded(SwgCuiChatWindow::Tab &) { ++count; }
        int count;
        int activeIndex;
    };

    void testMediatorHostBindings()
    {
        std::printf("-- the mediator host bindings (CuiMediator, CuiWorkspace, SwgCuiToolbar, ClientMacroManager, Game chat)\n");
        step("system message sink");
        CuiSystemMessageManager::install();
        SystemSink sink;
        CuiMediatorHost::Services &mediator = CuiMediatorHost::services();
        mediator.reportObjectOutOfRange = nullptr;
        mediator.textboxSelectAllAtEnd = nullptr;
        mediator.popContextWidgetsFor = nullptr;
        mediator.checkboxSetChecked = nullptr;
        SwgCuiToolbarHost::services().showCommandAcquiredMessage = nullptr;
        CuiWorkspace::hooks().releaseMouseLock = nullptr;
        CommandCppFuncs::services().printToChat = nullptr;

        step("install bindings");
        ScreenHostsInternal::installMediatorHostBindings();

        // CuiMediator::update: a window whose object is gone tells the player ("ui:sui_obj_lost") through CuiSystemMessageManager::sendFakeSystemMessage
        CHECK(static_cast<bool>(mediator.reportObjectOutOfRange));
        if (mediator.reportObjectOutOfRange)
            mediator.reportObjectOutOfRange(nullptr);
        CHECK_EQ(static_cast<int>(sink.got.size()), 1);

        step("reportObjectOutOfRange done");
        // SwgCuiToolbar::onCommandAdded: ui_skl:command_acquired_prose as a system message
        CHECK(static_cast<bool>(SwgCuiToolbarHost::services().showCommandAcquiredMessage));
        if (SwgCuiToolbarHost::services().showCommandAcquiredMessage)
            SwgCuiToolbarHost::services().showCommandAcquiredMessage("jump");
        CHECK_EQ(static_cast<int>(sink.got.size()), 2);

        step("toolbar message done");
        UIPage *const root = new UIPage;
        root->Attach(0);
        root->SetName("root");
        root->SetSize(UISize(800, 600));
        root->SetVisible(true);
        root->SetEnabled(true);
        UIManager::gUIManager().SetRootPage(root);

        // CuiMediator::activate: the focused text box selects all its text and puts the caret at its end
        CHECK(static_cast<bool>(mediator.textboxSelectAllAtEnd));
        step("root page made");
        UITextStyle *const font = makeFont();
        step("font made");
        UITextboxStyle *const textboxStyle = new UITextboxStyle;
        textboxStyle->SetName("tbs");
        textboxStyle->SetTextStyle(0, font);
        UITextbox *const textbox = new UITextbox;
        textbox->SetName("tb");
        textbox->SetSize(UISize(200, 20));
        step("textbox made");
        textbox->SetStyle(textboxStyle);
        step("style set");
        textbox->SetText(Unicode::narrowToWide("hello"));
        step("text set");
        if (mediator.textboxSelectAllAtEnd)
            mediator.textboxSelectAllAtEnd(*textbox);
        step("hook called");
        CHECK_EQ(textbox->GetSelectionStart(), 0L);
        CHECK_EQ(textbox->GetSelectionEnd(), 5L);
        CHECK_EQ(textbox->GetCaratIndex(), 5L);
        step("textbox checks done");
        textbox->Detach(nullptr);
        textboxStyle->Detach(nullptr);
        font->Detach(nullptr);
        step("textbox released");

        step("textbox done");
        // CuiMediator::deactivate: the popup menu owned by the page is popped from the context page
        CHECK(static_cast<bool>(mediator.popContextWidgetsFor));
        UIPage *const owner = new UIPage;
        owner->Attach(0);
        owner->SetName("owner");
        step("owner made");
        UIPopupMenu *const menu = new UIPopupMenu(owner);
        step("menu made");
        UIMenuContext::PushContextWidget(menu, 0, false);
        CHECK(UIMenuContext::GetContextPage() != nullptr);
        step("menu pushed");
        UIPage *const otherPage = new UIPage;
        otherPage->Attach(0);
        if (mediator.popContextWidgetsFor)
        {
            mediator.popContextWidgetsFor(*otherPage);                       // a page that owns no menu: the menu stays
            CHECK(UIMenuContext::GetContextPage() != nullptr);
            mediator.popContextWidgetsFor(*owner);
            CHECK(UIMenuContext::GetContextPage() == nullptr);

            // two menus of the page (a menu and its sub menu): the pop walks the context page's children backwards, the newest widget being the first child, so it
            // finds the OLDER menu, and PopContextWidgets pops it with everything pushed after it -- both are gone
            UIPopupMenu *const first = new UIPopupMenu(owner);
            UIPopupMenu *const second = new UIPopupMenu(owner);
            UIMenuContext::PushContextWidget(first, 0, false);
            UIMenuContext::PushContextWidget(second, 0, false);
            CHECK(UIMenuContext::GetContextPage() != nullptr && UIMenuContext::GetContextPage()->GetChildrenRef().size() == 2);
            mediator.popContextWidgetsFor(*owner);
            CHECK(UIMenuContext::GetContextPage() == nullptr);
            if (UIMenuContext::GetContextPage())
                UIMenuContext::PopContextWidgets(nullptr);
        }
        otherPage->Detach(0);
        owner->Detach(0);

        step("popup done");
        // CuiMediator's popup help checkbox: UICheckbox::SetChecked
        CHECK(static_cast<bool>(mediator.checkboxSetChecked));
        UICheckbox *const checkbox = new UICheckbox;
        if (mediator.checkboxSetChecked)
        {
            mediator.checkboxSetChecked(*checkbox, true, false);
            CHECK(checkbox->IsChecked());
            mediator.checkboxSetChecked(*checkbox, false, false);
            CHECK(!checkbox->IsChecked());
        }
        checkbox->Detach(nullptr);

        // CuiWorkspace::focusMediator releases the mouse lock of the workspace page
        CHECK(static_cast<bool>(CuiWorkspace::hooks().releaseMouseLock));
        if (CuiWorkspace::hooks().releaseMouseLock)
            CuiWorkspace::hooks().releaseMouseLock(*root);

        step("mouse lock done");
        // ClientMacroManager: without a host executing a macro dereferenced a null pointer; the production host sends the command line to the command parser
        ClientMacroManager::resetForTest();                                   // clears the host too: bind again
        ScreenHostsInternal::installMediatorHostBindings();
        RequestReceiver receiver;
        MessageDispatch::Callback callback;
        callback.connect(receiver, &RequestReceiver::onRequest, static_cast<CuiMessageQueueManager::Messages::CommandParserRequest *>(nullptr));
        g_commandRequests.clear();
        const ClientMacroManager::Data *const macro = ClientMacroManager::createNewMacroData("greeting", "/say+hello", "", false);
        CHECK(macro != nullptr);
        CHECK(ClientMacroManager::executeMacroByUserDefinedName("greeting", false));
        CHECK_EQ(static_cast<int>(g_commandRequests.size()), 1);
        CHECK(!g_commandRequests.empty() && g_commandRequests[0].find("/say hello") != std::string::npos);
        callback.disconnect(receiver, &RequestReceiver::onRequest, static_cast<CuiMessageQueueManager::Messages::CommandParserRequest *>(nullptr));
        ClientMacroManager::resetForTest();

        step("macro done");
        // SwgCuiServiceHost (holocron / service windows): performAction reaches the action manager, executeCommandByString the command parser
        {
            CuiActionManager::install();
            CountingAction serviceAction;
            CHECK(CuiActionManager::addAction("w17Service", &serviceAction, false));
            SwgCuiServiceHost::get().performAction("w17Service", Unicode::narrowToWide("p"));
            CHECK_EQ(serviceAction.performed, 1);
            CHECK(serviceAction.last == "w17Service@p");
            CuiActionManager::removeAction(&serviceAction);
            CuiActionManager::remove();
            callback.connect(receiver, &RequestReceiver::onRequest, static_cast<CuiMessageQueueManager::Messages::CommandParserRequest *>(nullptr));
            g_commandRequests.clear();
            CHECK(SwgCuiServiceHost::get().executeCommandByString("/holocron+topic", true));
            CHECK(g_commandRequests.size() == 1 && g_commandRequests[0] == "/holocron topic");
            callback.disconnect(receiver, &RequestReceiver::onRequest, static_cast<CuiMessageQueueManager::Messages::CommandParserRequest *>(nullptr));
        }

        // Game's chat output is the chat window: the text lands in the active tab of a window of the scene type
        CHECK(static_cast<bool>(CommandCppFuncs::services().printToChat));
        MinePane pane;
        SwgCuiChatWindow *const window = new SwgCuiChatWindow(0, &pane);
        window->registerWindow();
        SwgCuiChatWindow::Tab *const tab = window->addTab(SwgCuiChatWindow::ChannelId(), Unicode::String());
        CHECK(tab != nullptr);
        if (CommandCppFuncs::services().printToChat)
            CommandCppFuncs::services().printToChat(Unicode::narrowToWide("a line of system output"));
        CHECK(tab != nullptr && N(tab->getText()).find("a line of system output") != std::string::npos);
        delete window;                                                       // unregisters itself, deletes its tabs

        ScreenHostsInternal::removeMediatorHostBindings();
        UIManager::gUIManager().SetRootPage(nullptr);
        root->Detach(0);
    }

    // ---- 5. CuiIoWin --------------------------------------------------------------------------------------------------------------------------------------------
    int g_pointerToggled = 0;

    void testIoWin()
    {
        std::printf("-- CuiIoWin: reticleDeadZoneSize machine option, the pointer toggled action\n");
        CuiIoWin::Services &s = CuiIoWin::services();
        s.getRenderTargetSize = []() { return UISize(800, 600); };
        s.getUiRootSize = []() { return UISize(800, 600); };
        s.getUiMouseLocation = []() { return UIPoint(0, 0); };
        s.uiReleaseMouseLock = [](const UIPoint &) {};
        s.uiClearMouseCapture = []() {};
        s.mouseCursorSetPosition = [](int, int) {};
        s.mouseCursorGetPosition = []() { return UIPoint(0, 0); };
        s.uiSendMouseMove = [](int, int) {};
        s.isGameSceneActive = []() { return false; };
        s.isHudSceneTypeSpace = []() { return false; };
        s.getUseModelessInterface = []() { return true; };
        s.getMouseModeDefault = []() { return false; };
        s.isScreenCenterFixed = []() { return false; };
        s.performPointerToggledAction = nullptr;

        OptionManager *const machine = LocalMachineOptionManager::getManager();
        CHECK(machine != nullptr);
        const size_t optionsBefore = machine ? machine->getNumberOfRegisteredOptions() : 0;
        CuiIoWin *const win = new CuiIoWin;
        CHECK_EQ(machine ? machine->getNumberOfRegisteredOptions() : 0, optionsBefore + 1);      // ClientUserInterface / reticleDeadZoneSize

        // the last statement: the performAction(onPointerToggled) hook, once per toggle
        s.performPointerToggledAction = []() { ++g_pointerToggled; };
        g_pointerToggled = 0;
        win->setPointerInputActive(true);
        win->setPointerInputActive(false);
        CHECK_EQ(g_pointerToggled, 2);
        s.performPointerToggledAction = nullptr;
        delete win;
    }

    // ---- 6. GroundHudBindings -----------------------------------------------------------------------------------------------------------------------------------
    void testGroundHudBindings()
    {
        std::printf("-- GroundHudBindings: the install argument, the pointer toggled action, the conversation menu\n");
        CuiMediatorHost::reset();
        SwgCuiToolbarHost::reset();
        SwgCuiHudServices::reset();
        SwgCuiGroundRadarHost::reset();
        SwgCuiHudGround::resetHooks();
        PlayerObject::hooks().getGameInstallArgument = nullptr;
        CuiIoWin::services().performPointerToggledAction = nullptr;

        ConfigFile config;
        config.loadString("[ClientGame]\n\thudDisabled=0\n", ".", "<w17-01 test>");
        GroundHudBindings::install(config);

        CHECK(PlayerObject::hooks().getGameInstallArgument != nullptr);
        CHECK(static_cast<bool>(SwgCuiHudGround::hooks().createConversation));
        CHECK(static_cast<bool>(CuiIoWin::services().performPointerToggledAction));

        CuiActionManager::install();
        CountingAction action;
        CHECK(CuiActionManager::addAction("onPointerToggled", &action, false));
        if (CuiIoWin::services().performPointerToggledAction)
            CuiIoWin::services().performPointerToggledAction();
        CHECK_EQ(action.performed, 1);
        CuiActionManager::removeAction(&action);
        CuiActionManager::remove();
    }

    // 6a. the name tags of the targets (SwgCuiHud::updateObjectTags)
    class TestHud : public SwgCuiHud
    {
    public:
        explicit TestHud(UIPage &page) : SwgCuiHud(page) {}
        using SwgCuiHud::updateObjectTags;
    };

    std::vector<int64_t> g_nameTags;
    std::vector<std::pair<int64_t, int> > g_headMaxY;

    void testObjectTags()
    {
        std::printf("-- SwgCuiHud::updateObjectTags: the first defender and the look-at target get their name tag limited to the box's top\n");
        CuiMediatorHost::reset();
        SwgCuiHudServices::reset();
        SwgCuiHudServices::Services &s = SwgCuiHudServices::services();
        static NetworkId s_defender(5), s_lookAt(6);
        s.getPlayerId = []() { return NetworkId(1); };
        s.isShipMode = []() { return false; };
        s.getFirstDefender = [](const NetworkId &) { return s_defender; };
        s.getLookAtTarget = [](const NetworkId &) { return s_lookAt; };
        s.projectObjectBounds = [](const NetworkId &id, SwgCuiHudServices::ScreenRect &rect) { rect.left = 100; rect.top = 50 + static_cast<int>(id.getValue()); rect.right = 140; rect.bottom = 90 + static_cast<int>(id.getValue()); return true; };
        s.showTargetObjectName = [](const NetworkId &id) { g_nameTags.push_back(id.getValue()); };
        s.setObjectHeadPointMaxY = [](const NetworkId &id, int top) { g_headMaxY.push_back(std::make_pair(id.getValue(), top)); };

        UIPage *const top = new UIPage;
        top->Attach(0);
        top->SetName("top");
        top->SetSize(UISize(1000, 600));
        UIPage *const page = new UIPage;
        page->SetName("hud");
        page->SetSize(UISize(800, 600));
        top->AddChild(page);
        UIData *const codeData = new UIData;
        codeData->SetName("CodeData");
        codeData->SetProperty(UILowerString("selectionBoxPage"), Unicode::narrowToWide("box"));
        codeData->SetProperty(UILowerString("reticleImage"), Unicode::narrowToWide("reticle"));
        page->AddChild(codeData);
        UIImage *const reticle = new UIImage;
        reticle->SetName("reticle");
        reticle->SetSize(UISize(32, 32));
        page->AddChild(reticle);
        UIPage *const box = new UIPage;
        box->SetName("box");
        box->SetSize(UISize(40, 40));
        page->AddChild(box);
        UIManager::gUIManager().SetRootPage(top);
        TestHud *const hud = new TestHud(*page);
        hud->fetch();

        // the defender and the look-at target differ: both get a box top and a name tag, the defender first
        hud->updateObjectTags(NetworkId::cms_invalid, NetworkId(1));
        CHECK_EQ(static_cast<int>(g_nameTags.size()), 2);
        CHECK(g_nameTags.size() == 2 && g_nameTags[0] == 5 && g_nameTags[1] == 6);
        CHECK_EQ(static_cast<int>(g_headMaxY.size()), 2);
        CHECK(g_headMaxY.size() == 2 && g_headMaxY[0].first == 5 && g_headMaxY[0].second == 55 && g_headMaxY[1].first == 6 && g_headMaxY[1].second == 56);

        // the look-at target is the defender: one name tag, one box top
        g_nameTags.clear();
        g_headMaxY.clear();
        s_lookAt = s_defender;
        hud->updateObjectTags(NetworkId::cms_invalid, NetworkId(1));
        CHECK(g_nameTags.size() == 1 && g_nameTags[0] == 5);
        CHECK(g_headMaxY.size() == 1 && g_headMaxY[0].first == 5);

        // a hovered object gets a box top, no name tag from here (the hover name is switched on by SwgCuiHud::update)
        g_nameTags.clear();
        g_headMaxY.clear();
        hud->updateObjectTags(NetworkId(7), NetworkId(1));
        CHECK(g_nameTags.size() == 1 && g_nameTags[0] == 5);
        CHECK(g_headMaxY.size() == 2 && g_headMaxY[1].first == 7 && g_headMaxY[1].second == 57);

        // the production binding of the two services: the tag is limited to the box's top in CuiObjectTextManager
        SwgCuiHudServices::reset();
        HudTargeting::install();
        CHECK(static_cast<bool>(SwgCuiHudServices::services().showTargetObjectName));
        CHECK(static_cast<bool>(SwgCuiHudServices::services().setObjectHeadPointMaxY));
        if (SwgCuiHudServices::services().setObjectHeadPointMaxY)
        {
            SwgCuiHudServices::services().setObjectHeadPointMaxY(NetworkId(424242), 77);
            CHECK_EQ(CuiObjectTextManager::getObjectHeadPointMaxY(424242, nullptr), 77);
        }
        HudTargeting::remove();

        UIManager::gUIManager().SetRootPage(nullptr);
        hud->release();
        CuiMediator::garbageCollect(true);
        top->Detach(0);
    }

    // ---- 6b. the skill window's command icons ----------------------------------------------------------------------------------------------------------------
    void testCommandIconPath()
    {
        std::printf("-- SwgCuiCharacterHost::getCommandIconPath (SwgCuiSkills2Profession::updateCommands -> CuiIconManager::findIconImageStyle)\n");
        UIPage *const root = new UIPage;
        root->Attach(0);
        root->SetName("root");
        root->SetSize(UISize(800, 600));
        UIPage *const styles = new UIPage;
        styles->SetName("styles");
        root->AddChild(styles);
        UIPage *const icon = new UIPage;
        icon->SetName("icon");
        styles->AddChild(icon);
        UIPage *const command = new UIPage;
        command->SetName("command");
        icon->AddChild(command);
        UIImageStyle *const jump = new UIImageStyle;
        jump->SetName("jump");
        command->AddChild(jump);
        UIManager::gUIManager().SetRootPage(root);
        CuiIconManager::install();
        ScreenHostsInternal::installCharacterHost();
        CHECK(ScreenHostsInternal::isCharacterHostInstalled());
        CHECK(SwgCuiCharacterHost::get().getCommandIconPath("jump") == "/styles.icon.command.jump");   // the icon of the command: its style's full path
        CHECK(SwgCuiCharacterHost::get().getCommandIconPath("nosuchcommand").empty());               // no style (and no fallback style here): no icon
        ScreenHostsInternal::removeCharacterHost();
        CuiIconManager::remove();
        UIManager::gUIManager().SetRootPage(nullptr);
        root->Detach(0);
    }

    // ---- 7. NewbieTutorialRequest -------------------------------------------------------------------------------------------------------------------------------
    MessageDispatch::Emitter &emitter() { static MessageDispatch::Emitter e; return e; }
    void emitGame(const GameNetworkMessage &m)
    {
        GameMessageEnvelope envelope(m);
        emitter().emitMessage(envelope);
    }

    void testNewbieTutorialRequest()
    {
        std::printf("-- GroundSceneReceiver: NewbieTutorialRequest\n");
        std::vector<std::string> requests;
        GroundSceneReceiver receiver([](int) {}, [&requests](const std::string &request) { requests.push_back(request); });
        emitGame(NewbieTutorialRequest("zoomCamera"));
        emitGame(NewbieTutorialRequest("overlayMap"));
        emitGame(NewbieTutorialRequest("changeLookAtTarget"));
        CHECK_EQ(static_cast<int>(requests.size()), 3);
        if (requests.size() == 3)
        {
            CHECK(requests[0] == "zoomCamera");
            CHECK(requests[1] == "overlayMap");
            CHECK(requests[2] == "changeLookAtTarget");
        }
    }

    // ---- 8. the core and combat bindings ------------------------------------------------------------------------------------------------------------------------
    void testCoreAndCombatBindings()
    {
        std::printf("-- SwgCuiCoreBindings::resetChatRooms, FlyTextRenderer hide list\n");
        SwgCuiCoreHost::reset();
        SwgCuiCoreBindings::install();
        CHECK(static_cast<bool>(SwgCuiCoreHost::services().resetChatRooms));
        const std::vector<std::string> unbound = SwgCuiCoreBindings::getUnboundHooks();
        bool resetChatRoomsUnbound = false;
        for (size_t i = 0; i < unbound.size(); ++i)
            resetChatRoomsUnbound = resetChatRoomsUnbound || unbound[i] == "resetChatRooms";
        CHECK(!resetChatRoomsUnbound);
        if (SwgCuiCoreHost::services().resetChatRooms)
            SwgCuiCoreHost::services().resetChatRooms();                    // CuiChatRoomManager::reset: no rooms, nothing to clear
        SwgCuiCoreHost::reset();

        FlyTextRenderer::services().isHidden = nullptr;
        CuiCombatBindings::installFlyText();
        CHECK(static_cast<bool>(FlyTextRenderer::services().isHidden));
        if (FlyTextRenderer::services().isHidden)
            CHECK(!FlyTextRenderer::services().isHidden(NetworkId(4711)));      // no chat bubbles above this object: its fly text is shown
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    SetUnhandledExceptionFilter(&CrashTrace::filter);   // names the function of an access violation
    FoundationDebug::setThrowOnFatal(true);
    {   // the retail client runs the x87 in 24 bit precision
        unsigned int cw = 0;
        _controlfp_s(&cw, _PC_24, _MCW_PC);
    }
    PerThreadData::install();
    Transform::install();
    MemoryBlockManager::install(false);
    ObjectExternals::resetHooks();
    Object::install(false);
    {
        Unicode::UnicodeNarrowStringVector locales;
        locales.push_back("en");
        LocalizationManager::install(new NullFileFactory, locales, false);
    }
    Callback::install();
    OptionManager::setOptionManagersEnabled(true);
    LocalMachineOptionManager::install();
    CurrentUserOptionManager::install();
    try
    {
        testBindWiringSeams();
        testSceneManagerUpdates();
        testAwayFromKeyBoard();
        testMediatorHostBindings();
        testIoWin();
        testGroundHudBindings();
        testObjectTags();
        testCommandIconPath();
        testNewbieTutorialRequest();
        testCoreAndCombatBindings();
    }
    catch (const std::exception &e)
    {
        std::printf("EXCEPTION %s\n", e.what());
        return 2;
    }
    std::printf("w17_01_wiring_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
