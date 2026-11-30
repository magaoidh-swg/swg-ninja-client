// w21_03_image_designer_flow_test -- the image designer session from the server's ImageDesignStartMessage to the open windows.
//
// The message is the one the Core3 server writes (ImageDesignMessage.h: ObjectControllerMessage(object, 0x1B, 0x23A), the designer, the target, the tent, the ascii holo emote; the
// writer below is written from Core3, not from the client's code).  It runs the whole chain of the executable except the scene and the network:
//   bytes -> ObjControllerMessage -> ControllerWireBridge::makeQueueData -> PlayerCreatureController::handleMessage -> PlayerMessageBindings'
//   performUiAction -> CuiManagersHost (ManagersServices) -> CuiActionManager::performAction -> SwgCuiHudAction::performAction -> the router the HUD owns ->
//   ScreenHostsInternal's image designer route (ImageDesignerRoutes.cpp) -> CuiMediatorFactory::activateInWorkspace -> SwgCuiImageDesignerDesigner / Recipient on the page copied
//   from the UI tree -> setTerminal / setCurrentHoloemote / setRecipient or setDesigner -> SharedImageDesignerManager's session and the first ImageDesignChange the designer sends.
// Without the route the action stops in SwgCuiHudAction::performAction and neither window opens.
//
// The windows are the real mediators on the pages of tests/imageDesigner (the designer page with the widgets of the real SwgCuiAvatarCustomizationBase base class, the recipient page
// with two 3D viewer stand-ins), the creatures are real CreatureObjects and the session manager is the real SharedImageDesignerManager.  No client install is needed.
#include "TestHarness.h"
#include "ImageDesignerTestSupport.h"

#include "BasicRangedIntCustomizationVariable.h"
#include "ClientImageDesignerManager.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientObjectTemplate.h"
#include "ControllerPayloads.h"
#include "ControllerWireBridge.h"
#include "CuiActionManager.h"
#include "CustomizationData.h"
#include "CuiManagersHost.h"
#include "CuiMediatorFactory.h"
#include "CuiMediatorHost.h"
#include "NetworkIdManager.h"
#include "ObjControllerMessages.h"
#include "PlayerCreatureController.h"
#include "PlayerMessageBindings.h"
#include "PlayerMessageExternals.h"
#include "ProsePackageManagerClient.h"
#include "ScreenHostsInternal.h"
#include "SwgCuiHudAction.h"
#include "SwgCuiImageDesignerRecipient.h"
#include "SwgCuiImageDesignerSetup.h"
#include "SwgCuiToolbarHost.h"
#include "UIManager.h"

#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <typeinfo>
#include <vector>

using namespace IdTest;

namespace
{
    const int64_t c_designerId = 1001;
    const int64_t c_recipientId = 1002;
    const int64_t c_tentId = 7777;

    // ---- Core3 / engine3 BaseMessage: little endian, ascii = u16 length + bytes ---------------------------------------------------------------------------------------
    struct Core3Packet
    {
        std::vector<uint8_t> b;
        void insertByte(unsigned v) { b.push_back(static_cast<uint8_t>(v)); }
        void insertShort(unsigned v) { insertByte(v & 0xff); insertByte((v >> 8) & 0xff); }
        void insertInt(uint32_t v) { insertShort(v & 0xffff); insertShort(v >> 16); }
        void insertLong(uint64_t v) { insertInt(static_cast<uint32_t>(v & 0xffffffffull)); insertInt(static_cast<uint32_t>(v >> 32)); }
        void insertAscii(const std::string &s) { insertShort(static_cast<unsigned>(s.size())); b.insert(b.end(), s.begin(), s.end()); }
    };

    // ImageDesignStartMessage(object, designer, targetPlayer, tentID, holoemote)
    std::vector<uint8_t> core3ImageDesignStart(uint64_t object, uint64_t designer, uint64_t target, uint64_t tent, const std::string &holoEmote)
    {
        Core3Packet p;
        p.insertShort(0x05);
        p.insertInt(0x80CE5E46);
        p.insertInt(0x1B);
        p.insertInt(0x023A);
        p.insertLong(object);
        p.insertInt(0x00);
        p.insertLong(designer);
        p.insertLong(target);
        p.insertLong(tent);
        p.insertAscii(holoEmote);
        return p.b;
    }

    // ---- the workspace: records the mediators it is given and finds them again by type (CuiMediatorFactory::getInWorkspace asks it for the duplicate-only windows) -------------
    class RecordingWorkspace : public CuiWorkspaceHost
    {
    public:
        explicit RecordingWorkspace(UIPage &page) : m_page(page) {}
        virtual bool getEnabled() const { return true; }
        virtual void updateGlow() {}
        virtual bool hasMediator(const CuiMediator &mediator) const
        {
            for (size_t i = 0; i < added.size(); ++i)
                if (added[i] == &mediator)
                    return true;
            return false;
        }
        virtual void addMediator(CuiMediator &mediator)
        {
            added.push_back(&mediator);
            mediator.setContainingWorkspace(this);
        }
        virtual void focusMediator(CuiMediator &, bool) {}
        virtual void close(CuiMediator &) {}
        virtual void iconify(CuiMediator &) {}
        virtual void maximize(CuiMediator &) {}
        virtual void restore(CuiMediator &) {}
        virtual UIPage &getPage() { return m_page; }
        virtual CuiMediator *findMediatorByType(const std::type_info &type)
        {
            for (size_t i = 0; i < added.size(); ++i)
                if (typeid(*added[i]) == type)
                    return added[i];
            return nullptr;
        }
        virtual void autoPositionMovingRect(UIWidget &, const UIRect &, bool) {}
        std::vector<CuiMediator *> added;

    private:
        UIPage &m_page;
    };

    // ---- the HUD's action as the action registry sees it (GroundHudToolbar's adapter) ----------------------------------------------------------------------------------
    class ToolbarAdapter : public CuiAction
    {
    public:
        explicit ToolbarAdapter(SwgCuiToolbarHost::Action *action) : m_action(action) {}
        virtual bool performAction(const std::string &id, const Unicode::String &params) const { return m_action->performAction(id, params); }

    private:
        SwgCuiToolbarHost::Action *m_action;
    };
    std::vector<ToolbarAdapter *> &adapters() { static std::vector<ToolbarAdapter *> v; return v; }

    // ---- the world ----------------------------------------------------------------------------------------------------------------------------------------------------
    struct ProseHost : public ProsePackageManagerClient::Host
    {
        virtual void *getObjectById(const NetworkId &) { return nullptr; }
        virtual bool getRawMessage(const StringId &id, void *, void *, Unicode::String &raw) { raw = id.localize(); return true; }
        virtual Unicode::String process(const Unicode::String &raw, const CuiStringVariablesData &) { return raw; }
    };
    ProseHost s_proseHost;

    ClientObject *g_controllerObject = nullptr;
    PlayerCreatureController *g_controller = nullptr;
    Object *g_localPlayer = nullptr;
    Object *getLocalPlayer() { return g_localPlayer; }

    struct Scene
    {
        TestHost host;
        CreatureObject *designer, *recipient, *bystander;
        CreatureObject *dollA, *dollB;
        UIPage *tree;
        RecordingWorkspace *workspace;
        Object *(*previousGetPlayer)();

        explicit Scene(CreatureObject *localPlayer)
        {
            std::printf("   [scene begin]\n");
            SharedImageDesignerManager::endSession(NetworkId(c_designerId));
            SharedImageDesignerManager::endSession(NetworkId(c_recipientId));
            std::map<std::string, int> mods;
            mods["body"] = 2;
            mods["face"] = 3;
            mods["markings"] = 0;
            mods["hair"] = 4;
            designer = makeCreature(c_designerId, mods);
            recipient = makeCreature(c_recipientId);
            bystander = makeCreature(1003);
            dollA = makeCreature(3001);
            dollB = makeCreature(3002);
            host.player = localPlayer == nullptr ? designer : localPlayer;
            host.dolls.push_back(dollA);
            host.dolls.push_back(dollB);
            host.now = 5000;
            SwgCuiImageDesignerHost::setHost(&host);
            installBaseHooks();
            g_localPlayer = host.player;
            previousGetPlayer = ClientObjectExternals::hooks().getPlayer;
            ClientObjectExternals::hooks().getPlayer = &getLocalPlayer;

            // the UI tree the mediator factory copies the pages from: "/pda.imagedesigner.designer" and ".recipient" below the root, and the game workspace page
            const std::string doc = "<Page Name='Root' Size='800,600'><Page Name='pda' Size='800,600'><Page Name='imagedesigner' Size='800,600'>" + designerPageXml("designer") +
                                    recipientPageXml("recipient") + "</Page></Page><Page Name='Workspace' Size='800,600'/></Page>";
            TestLoader loader;
            UILoader::UIObjectList tops;
            const bool ok = loader.LoadFromString(doc, tops) && !tops.empty();
            CHECK(ok);
            tree = ok ? dynamic_cast<UIPage *>(tops.front()) : nullptr;
            if (tree)
                tree->Link();
            UIManager::gUIManager().SetRootPage(tree);
            workspace = new RecordingWorkspace(*dynamic_cast<UIPage *>(tree->GetChild("Workspace")));
            CuiMediatorHost::services().getGameWorkspace = [this]() -> CuiWorkspaceHost * { return workspace; };
            CuiMediatorFactory::install();
            SwgCuiImageDesignerSetup::installMediators();                      // WS_ImageDesignerDesigner / WS_ImageDesignerRecipient on "/pda.imagedesigner.designer" / ".recipient"
        }

        ~Scene()
        {
            std::printf("   [scene end]\n");
            CuiMediator::updateAll(0.0f);
            for (size_t i = 0; i < workspace->added.size(); ++i)
                workspace->added[i]->release();
            CuiMediator::updateAll(0.0f);
            CuiMediator::garbageCollect(true);
            CuiMediatorFactory::remove();
            CuiMediatorHost::services().getGameWorkspace = nullptr;
            UIManager::gUIManager().SetRootPage(nullptr);
            delete workspace;
            resetBaseHooks();
            SwgCuiImageDesignerHost::setHost(nullptr);
            SharedImageDesignerManager::endSession(NetworkId(c_designerId));
            SharedImageDesignerManager::endSession(NetworkId(c_recipientId));
            ClientObjectExternals::hooks().getPlayer = previousGetPlayer;
            g_localPlayer = nullptr;
            destroyCreature(designer);
            destroyCreature(recipient);
            destroyCreature(bystander);
            destroyCreature(dollA);
            destroyCreature(dollB);
        }

        template <class T> T *find() const
        {
            for (size_t i = 0; i < workspace->added.size(); ++i)
                if (T *const t = dynamic_cast<T *>(workspace->added[i]))
                    return t;
            return nullptr;
        }
    };

    // the server's message through the controller (the actor is the object the message belongs to; the controller is the local player's)
    void deliver(const std::vector<uint8_t> &bytes)
    {
        Archive::ByteStream stream(bytes.data(), bytes.size());
        Archive::ReadIterator ri = stream.begin();
        const ObjControllerMessage message(ri);
        CHECK_EQ(message.getMessageId(), 0x23A);
        std::unique_ptr<MessageQueue::Data> data(ControllerWireBridge::makeQueueData(message));
        CHECK(data != nullptr);
        std::printf("   [deliver: dispatch]\n");
        g_controller->handleMessage(0x23A, message.getValue(), data.get(), message.getFlags());
        std::printf("   [deliver: update]\n");
        CuiMediator::updateAll(0.0f);                    // the windows open on the next frame (CuiMediator::openNextFrame)
        std::printf("   [deliver: done]\n");
    }

    // =========================================================================================================================================================== 1
    void testDesignerWindowOpens()
    {
        std::printf("-- the designer: Core3's ImageDesignStartMessage opens WS_ImageDesignerDesigner on the recipient with the tent and the holo emote\n");
        Scene s(nullptr);                                // the local player is the designer
        deliver(core3ImageDesignStart(c_designerId, c_designerId, c_recipientId, c_tentId, "holoEmoteHearts"));
        SwgCuiImageDesignerDesigner *const d = s.find<SwgCuiImageDesignerDesigner>();
        CHECK(d != nullptr);
        CHECK(s.find<SwgCuiImageDesignerRecipient>() == nullptr);
        if (!d)
            return;
        CHECK(d->isActive());
        CHECK(d->getRecipientId() == NetworkId(c_recipientId) && d->getTerminalId() == NetworkId(c_tentId) && d->getCurrentHoloEmote() == "holoEmoteHearts");
        CHECK(d->getRecipientCreature() == s.recipient && d->getPaperDoll() == s.dollA);
        SharedImageDesignerManager::Session session;
        CHECK(SharedImageDesignerManager::getSession(NetworkId(c_designerId), session));
        CHECK(session.designerId == NetworkId(c_designerId) && session.recipientId == NetworkId(c_recipientId) && session.terminalId == NetworkId(c_tentId));
        CHECK(session.bodySkillMod == 2 && session.faceSkillMod == 3 && session.hairSkillMod == 4);
        // the first ImageDesignChange (0x238) the window sends: from the designer, not accepted, origin designer
        CHECK(!s.host.sent.empty());
        if (!s.host.sent.empty())
        {
            const SentMessage &m = s.host.sent[0];
            CHECK(m.messageId == 0x238 && m.sender == c_designerId && !m.fields.accepted && m.fields.origin == 0);
            CHECK(m.fields.designerId == NetworkId(c_designerId) && m.fields.recipientId == NetworkId(c_recipientId) && m.fields.terminalId == NetworkId(c_tentId));
        }
        // the base class's 3D view shows the paper doll once the window is active (SwgCuiAvatarCustomizationBase::setObject through performActivate)
        FakeViewer *const viewer = dynamic_cast<FakeViewer *>(d->getObjectViewer());
        CHECK(viewer != nullptr && viewer->object == static_cast<Object *>(s.dollA));
        // the second start of the same window reuses it (activateInWorkspace answers the instance made this frame / found by type) and resets the recipient
        s.host.sent.clear();
        deliver(core3ImageDesignStart(c_designerId, c_designerId, c_recipientId, c_tentId, ""));
        CHECK(s.find<SwgCuiImageDesignerDesigner>() == d);
    }

    void testDesignerWithoutHoloEmote()
    {
        std::printf("-- the designer: the empty holo emote is the literal \"none\" in the action text and leaves the window's holo emote alone\n");
        Scene s(nullptr);
        deliver(core3ImageDesignStart(c_designerId, c_designerId, c_recipientId, 0, ""));
        SwgCuiImageDesignerDesigner *const d = s.find<SwgCuiImageDesignerDesigner>();
        CHECK(d != nullptr);
        if (d)
            CHECK(d->getCurrentHoloEmote().empty() && d->getTerminalId() == NetworkId() && d->getRecipientId() == NetworkId(c_recipientId));
    }

    void testRecipientWindowOpens()
    {
        std::printf("-- the recipient: the same message opens WS_ImageDesignerRecipient with the designer, the tent and the holo emote\n");
        Scene s(nullptr);
        Scene &scene = s;
        g_localPlayer = scene.recipient;                 // the local player is the recipient
        scene.host.player = scene.recipient;
        deliver(core3ImageDesignStart(c_recipientId, c_designerId, c_recipientId, c_tentId, "holoEmoteBeehive"));
        SwgCuiImageDesignerRecipient *const r = s.find<SwgCuiImageDesignerRecipient>();
        CHECK(r != nullptr);
        CHECK(s.find<SwgCuiImageDesignerDesigner>() == nullptr);
        if (!r)
            return;
        CHECK(r->isActive());
        CHECK(r->getDesignerId() == NetworkId(c_designerId) && r->getTerminalId() == NetworkId(c_tentId) && r->getCurrentHoloEmote() == "holoEmoteBeehive");
        CHECK(r->getDesignerCreature() == s.designer);
        CHECK(r->getBeforeDoll() == s.dollA && r->getAfterDoll() == s.dollB);        // two copies of the recipient: before and after
        SharedImageDesignerManager::Session session;
        CHECK(SharedImageDesignerManager::getSession(NetworkId(c_designerId), session));
        CHECK(session.designerId == NetworkId(c_designerId) && session.recipientId == NetworkId(c_recipientId) && session.terminalId == NetworkId(c_tentId));
        // both viewers of the page show their doll (the recipient's constructor drove them through SwgCuiImageDesignerViewer)
        FakeViewer *const before = dynamic_cast<FakeViewer *>(r->getPage().GetObjectFromPath("viewerBefore"));
        FakeViewer *const after = dynamic_cast<FakeViewer *>(r->getPage().GetObjectFromPath("viewerAfter"));
        CHECK(before && after && before->object == s.dollA && after->object == s.dollB);
    }

    void testNobodyElse()
    {
        std::printf("-- a player who is neither the designer nor the recipient gets no window; the route ignores a malformed action text\n");
        Scene s(nullptr);
        s.host.player = s.bystander;
        g_localPlayer = s.bystander;
        deliver(core3ImageDesignStart(1003, c_designerId, c_recipientId, c_tentId, "holoEmoteHearts"));
        CHECK(s.find<SwgCuiImageDesignerDesigner>() == nullptr && s.find<SwgCuiImageDesignerRecipient>() == nullptr);

        // the route alone: anything but three tokens does nothing and still answers true; another id is not the route's
        CHECK(ScreenHostsInternal::routeImageDesignerAction("imageDesignerDesigner", Unicode::narrowToWide(std::string("1002 7777"))));
        CHECK(ScreenHostsInternal::routeImageDesignerAction("imageDesignerRecipient", Unicode::narrowToWide(std::string("1001 7777 none extra"))));
        CHECK(ScreenHostsInternal::routeImageDesignerAction("imageDesignerDesigner", Unicode::String()));
        CuiMediator::updateAll(0.0f);
        CHECK(s.find<SwgCuiImageDesignerDesigner>() == nullptr && s.find<SwgCuiImageDesignerRecipient>() == nullptr);
        CHECK(!ScreenHostsInternal::routeImageDesignerAction("missionBrowser", Unicode::narrowToWide(std::string("1 2 none"))));
    }

    void testRouteChain()
    {
        std::printf("-- the route wraps the HUD's router: other ids fall through to it, the two ids never reach it\n");
        SwgCuiToolbarHost::Services &services = SwgCuiToolbarHost::services();
        std::vector<std::string> seen;
        ScreenHostsInternal::removeImageDesignerRoutes();
        services.routeAction = [&seen](const std::string &id, const Unicode::String &, SwgCuiHud *, SwgCuiHudWindowManager *) -> bool { seen.push_back(id); return id == "planetMap"; };
        ScreenHostsInternal::installImageDesignerRoutes();
        CHECK(ScreenHostsInternal::isImageDesignerRoutesInstalled());
        CHECK(services.routeAction("planetMap", Unicode::String(), nullptr, nullptr));
        CHECK(!services.routeAction("holocron", Unicode::String(), nullptr, nullptr));
        CHECK(seen.size() == 2 && seen[0] == "planetMap" && seen[1] == "holocron");
        seen.clear();
        CHECK(services.routeAction("imageDesignerDesigner", Unicode::String(), nullptr, nullptr));        // no window without a tree: the factory has no constructor, the route still answers true
        CHECK(seen.empty());
        ScreenHostsInternal::removeImageDesignerRoutes();
        CHECK(!ScreenHostsInternal::isImageDesignerRoutesInstalled());
        CHECK(services.routeAction("imageDesignerDesigner", Unicode::String(), nullptr, nullptr) == false && seen.size() == 1);     // the old router is back
        services.routeAction = nullptr;
        ScreenHostsInternal::installImageDesignerRoutes();
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    setUpEnvironment();
    BasicRangedIntCustomizationVariable::install();
    CustomizationData::install();
    SharedImageDesignerManager::install();
    ClientImageDesignerManager::install();
    ProsePackageManagerClient::setHost(&s_proseHost);
    {
        ConfigFile cfg;
        cfg.loadString("[SharedGame]\nmaxCreatureSkillModBonus=25\n", "", "test");
        ConfigSharedGame::install(cfg);
    }

    // the chain of the executable: the controller of the local player, the performUiAction hook, the action registry, the HUD's action object, the route
    ClientObjectExternals::resetHooks();
    ClientObjectTemplate *tmpl = new ClientObjectTemplate("object/test/shared_w21_03.iff");
    g_controllerObject = new ClientObject(tmpl);
    g_controllerObject->setNetworkId(NetworkId(31337));
    NetworkIdManager::addObject(*g_controllerObject);
    g_controller = new PlayerCreatureController(g_controllerObject);
    PlayerMessageBindings::install();
    ScreenHostsInternal::installManagersServices();                      // CuiManagersHost's performAction -> CuiActionManager::performAction
    CuiActionManager::install();
    SwgCuiToolbarHost::services().addAction = [](const std::string &id, SwgCuiToolbarHost::Action *action, bool)
    {
        adapters().push_back(new ToolbarAdapter(action));
        CuiActionManager::addAction(id, adapters().back(), false);
    };
    SwgCuiHudAction hudAction(nullptr, nullptr);                         // registers its ids
    CHECK(CuiActionManager::hasAction("imageDesignerDesigner") && CuiActionManager::hasAction("imageDesignerRecipient"));
    ScreenHostsInternal::installImageDesignerRoutes();

    testDesignerWindowOpens();
    testDesignerWithoutHoloEmote();
    testRecipientWindowOpens();
    testNobodyElse();
    testRouteChain();

    std::printf("w21_03_image_designer_flow_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
