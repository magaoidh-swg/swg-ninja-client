// w8_12_lottery_test -- SwgCuiGroupLootLottery, its ContainerFilter and IconCallback on a real UI tree with the real SwgCuiContainerProviderDefault over a real
// VolumeContainer.  The inventory container viewer (SwgCuiInventoryContainer) is a fake behind SocialHost.  The expected values are derived by hand from the
// behaviour of the original client.
#include "NmTestSupport.h"

#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientObjectTemplate.h"
#include "ContainedByProperty.h"
#include "CuiMediator.h"
#include "NetworkIdManager.h"
#include "NoRenderAppearance.h"
#include "ObjectExternals.h"
#include "ObjectNotification.h"
#include "PerThreadData.h"
#include "SocialHost.h"
#include "SocialTestSupport.h"
#include "SwgCuiContainerProviderDefault.h"
#include "SwgCuiGroupLootLottery.h"
#include "SwgCuiProviderHost.h"
#include "UIMessage.h"
#include "VolumeContainer.h"
#include "VolumeContainmentProperty.h"
#include "X87Precision.h"

#include <algorithm>
#include <filesystem>
#include <map>

namespace
{
    using namespace SocialTest;

    class CountingNotification : public ObjectNotification
    {
    public:
        virtual void addToWorld(Object &) const {}
    };

    std::map<int64_t, Object *> &idMap()
    {
        static std::map<int64_t, Object *> m;
        return m;
    }

    void setupWorld()
    {
        ClientObjectExternals::resetHooks();
        ClientObjectExternals::hooks().getTangibleNotification = []() -> const ObjectNotification * { static CountingNotification n; return &n; };
        ClientObjectExternals::hooks().volumeContainerRecalculate = [](Property *) {};
        ObjectExternals::hooks().networkIdManagerAddObject = [](Object *o) { idMap()[o->getNetworkId().getValue()] = o; NetworkIdManager::addObject(*o); };
        ObjectExternals::hooks().networkIdManagerRemoveObject = [](Object *o)
        {
            NetworkIdManager::removeObject(*o);
            std::map<int64_t, Object *>::iterator i = idMap().find(o->getNetworkId().getValue());
            if (i != idMap().end() && i->second == o)
                idMap().erase(i);
        };
        ClientObjectExternals::hooks().getObjectById = [](const NetworkId &id) -> Object *
        {
            std::map<int64_t, Object *>::iterator i = idMap().find(id.getValue());
            return i == idMap().end() ? nullptr : i->second;
        };
        ObjectExternals::hooks().containedByPropertyGetContainedBy = [](const ContainedByProperty *p) -> Object *
        {
            std::map<int64_t, Object *>::iterator i = idMap().find(p->getContainedByNetworkId().getValue());
            return i == idMap().end() ? nullptr : i->second;
        };
    }

    int64_t g_nextId = 9000;

    ClientObject *makeObject()
    {
        ClientObject *o = new ClientObject(new ClientObjectTemplate("object/test/shared_unit.iff"));
        o->setNetworkId(NetworkId(g_nextId++));
        if (!o->getContainedByProperty())
            o->addProperty(*new ContainedByProperty(*o, nullptr));
        o->addProperty(*new VolumeContainmentProperty(*o, 1));
        o->setAppearance(new NoRenderAppearance(nullptr));
        return o;
    }

    VolumeContainer *makeContainer(ClientObject &owner)
    {
        VolumeContainer *vc = new VolumeContainer(owner, 100);
        owner.addProperty(*vc);
        return vc;
    }

    void put(VolumeContainer &vc, ClientObject &item)
    {
        Container::ContainerErrorCode error = Container::CEC_Success;
        const bool added = vc.add(item, error);
        CHECK(added, "container add (error %d)", static_cast<int>(error));
    }

    struct ProviderHost : public SwgCuiProviderHost
    {
        ProviderHost() : player(nullptr) {}
        ClientObject *player;
        std::string scene = "tatooine";
        std::vector<std::string> sounds;
        std::vector<ClientWaypointObject *> pois;
        virtual ClientObject *getClientPlayer() { return player; }
        virtual const std::string &getSceneId() { return scene; }
        virtual void getInventoryState(SwgCuiContainerProvider::ObjectWatcherVector &) {}
        virtual void setInventoryState(const SwgCuiContainerProvider::ObjectWatcherVector &) {}
        virtual void playUiSound(const std::string &n) { sounds.push_back(n); }
        virtual const std::vector<ClientWaypointObject *> &getPoiData() { return pois; }
    };

    // the fake container viewer: a mediator on the "ContainerPage" and a scripted selection
    class FakeMediator : public CuiMediator
    {
    public:
        explicit FakeMediator(UIPage &page) : CuiMediator("FakeContainer", page) {}
        virtual ~FakeMediator() {}
    };

    struct FakeViewer : SocialHost::LotteryViewer
    {
        explicit FakeViewer(UIPage &page) : mediator(new FakeMediator(page)), provider(nullptr), filter(nullptr), providerSets(0), filterSets(0)
        {
            mediator->fetch();
        }
        ~FakeViewer() { mediator->release(); }
        CuiMediator &getMediator() override { return *mediator; }
        void setProvider(SwgCuiContainerProvider *p) override { provider = p; ++providerSets; }
        void setFilter(SwgCuiInventoryContainerFilter *f) override { filter = f; ++filterSets; }
        void getSelectedObjects(std::vector<Object *> &out) const override { out = selected; }

        FakeMediator *mediator;
        SwgCuiContainerProvider *provider;
        SwgCuiInventoryContainerFilter *filter;
        int providerSets, filterSets;
        std::vector<Object *> selected;
    };

    struct LotteryHost : RecordingHost
    {
        FakeViewer *viewer = nullptr;
        SocialHost::LotteryViewer *createLotteryViewer(UIPage &page) override
        {
            viewer = new FakeViewer(page);
            return viewer;
        }
    };

    const char *const kLotteryDoc =
        "<Page Name='root' Size='800,600'><Page Name='PDA' Size='800,600'><Page Name='lottery' Size='300,200'>"
        "<Data Name='CodeData' buttonNone='buttonNone' buttonSelection='buttonSelection' buttonAll='buttonAll' timerHolster='timerHolster' timer='timer' ContainerPage='ContainerPage'/>"
        "<Button Name='buttonNone'/><Button Name='buttonSelection'/><Button Name='buttonAll'/><Page Name='timerHolster' Size='300,10'/><Page Name='timer' Size='0,10'/>"
        "<Page Name='ContainerPage' Size='200,100'/></Page></Page></Page>";

    std::string joined(const std::vector<NetworkId> &v)
    {
        std::string s;
        for (size_t i = 0; i < v.size(); ++i)
            s += (i ? "," : "") + std::to_string(v[i].getValue());
        return s;
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    {
        std::error_code ec;
        const std::filesystem::path scratch = std::filesystem::temp_directory_path(ec) / "swg_w812_lottery_test";
        std::filesystem::create_directories(scratch, ec);
        std::filesystem::current_path(scratch, ec);
    }
    PerThreadData::install();
    PerThreadData::threadInstall();
    FoundationDebug::setFatalHook([](const char *text) { std::printf("FATAL: %s\n", text); });
    FoundationDebug::setReportSink(&nm::warnSink);
    setupWorld();

    // ---- the filter and the icon callback ---------------------------------------------------------------------------------------------------------------------
    std::printf("-- ContainerFilter / IconCallback\n");
    {
        SwgCuiGroupLootLotteryNamespace::ContainerFilter filter;
        CHECK(filter.iconCallback != nullptr, "the filter creates the icon callback");
        UIMessage msg;
        int taken = 0;
        bool exact = true;
        for (int t = 0; t < static_cast<int>(UIMessage::NumMessages); ++t)
        {
            msg.Type = static_cast<UIMessage::MessageType>(t);
            const bool expected = (t >= 0x18 && t <= 0x1d) || (t >= 0xb && t <= 0xd);
            if (filter.overrideMessage(nullptr, msg) != expected)
                exact = false;
            if (expected)
                ++taken;
        }
        CHECK(exact && taken == 9, "overrideMessage takes the drag messages 24..29 and the double clicks 11..13 and nothing else (%d of them)", taken);
        const SwgCuiGroupLootLotteryNamespace::IconCallback callback;
        Unicode::String tip = W("tip");
        callback.overrideTooltip(*static_cast<ClientObject *>(nullptr), tip);
        CHECK(tip == W("tip"), "overrideTooltip leaves the tooltip alone");
        CHECK(!callback.overrideDoubleClick(*static_cast<UIWidget *>(nullptr)), "overrideDoubleClick is false");
    }

    // ---- the window ------------------------------------------------------------------------------------------------------------------------------------------------
    std::printf("-- SwgCuiGroupLootLottery\n");
    ProviderHost providerHost;
    SwgCuiProviderHost::setHost(&providerHost);
    nm::TestHost managers;
    CuiManagersHost::setHost(&managers);
    LotteryHost host;
    SocialHost::setHost(&host);

    ClientObject *bag = makeObject();
    VolumeContainer *vc = makeContainer(*bag);
    ClientObject *items[3];
    for (int i = 0; i < 3; ++i)
    {
        items[i] = makeObject();
        put(*vc, *items[i]);
    }
    ClientObject *stranger = makeObject();

    UIPage *root = loadPage(kLotteryDoc, nullptr);
    CHECK(root != nullptr, "the lottery pages load");
    if (!root)
        return 1;

    SwgCuiGroupLootLottery *window = SwgCuiGroupLootLottery::create(*root, bag);
    CHECK(window != nullptr && host.viewer != nullptr, "create builds the window from /PDA.lottery and its viewer");
    if (!window || !host.viewer)
        return 1;
    window->fetch();
    CHECK(host.viewer->providerSets == 1 && host.viewer->filterSets == 1 && host.viewer->provider == window->getProvider() && host.viewer->filter != nullptr, "the viewer got the provider and the filter");
    CHECK(window->getContainerObject() == bag && window->getProvider()->getContainerObject() == bag, "the provider shows the loot container");
    CHECK(window->isCloseable() && window->isCloseDeactivates() && window->getElapsedSeconds() == 0.0f, "closeable, close deactivates, no time passed");
    CHECK(SwgCuiGroupLootLottery::find(bag) == nullptr && SwgCuiGroupLootLottery::getOpenWindowCount() == 0, "find only looks at ACTIVATED windows: none yet");
    CHECK(SwgCuiGroupLootLottery::getCascadeOffset().x == 20 && SwgCuiGroupLootLottery::getCascadeOffset().y == 40, "the cascade offset");

    window->activate(nullptr);
    CHECK(window->isActive() && SwgCuiGroupLootLottery::getOpenWindowCount() == 1 && SwgCuiGroupLootLottery::find(bag) == window, "activation registers the window");
    CHECK(host.viewer->mediator->isActive(), "the viewer is activated with it");
    CHECK(window->containsObject(items[1]) && window->containsObject(items[0]) && !window->containsObject(stranger), "containsObject");
    CHECK(!SwgCuiGroupLootLottery::canBeManipulated(items[2]) && SwgCuiGroupLootLottery::canBeManipulated(stranger), "canBeManipulated: lottery items cannot be manipulated");

    // a second window is placed (20, 40) from the first one
    {
        FakeViewer *const firstViewer = host.viewer;
        UIPage &lotteryPage = window->getPage();
        const UIPoint before = lotteryPage.GetLocation();
        SwgCuiGroupLootLottery *second = SwgCuiGroupLootLottery::create(*root, bag);
        CHECK(second != nullptr && lotteryPage.GetLocation().x == before.x + 20 && lotteryPage.GetLocation().y == before.y + 40, "a second window cascades by (20, 40)");
        if (second)
        {
            second->fetch();
            second->release();
        }
        lotteryPage.SetLocation(before, false);
        host.viewer = firstViewer;
        CuiMediator::garbageCollect(true);
    }

    // -- the countdown
    window->update(3.7f);
    CHECK(window->getElapsedSeconds() > 3.69f && window->getElapsedSeconds() < 3.71f, "update adds the frame time");
    // width = __ftol((1.0f - elapsed / 30.0f) * holster.width).  With elapsed = 3.7f (3.70000004768...) and the 300 wide holster the exact product is
    // 262.99999952..., truncated to 262 at the 53 bit precision of the tests; at the retail 24 bit precision each step rounds to float and the product is 263.0
    const int expectedWidth = X87::precision24() ? 263 : 262;
    CHECK(window->getTimer()->GetSize().x == expectedWidth && window->getTimer()->GetSize().y == 10, "the timer bar shows the remaining fraction of the holster (%d): %d",
          expectedWidth, static_cast<int>(window->getTimer()->GetSize().x));
    CHECK(!window->isCloseNextFrame() && host.sentSelections.empty(), "nothing is sent before the timeout");

    // without a player creature (no controller) nothing is sent and the window does not close
    host.playerCreature = false;
    window->OnButtonPressed(window->getButtonNone());
    CHECK(host.sentSelections.empty() && !window->isCloseNextFrame(), "no player creature: nothing sent, the window stays");
    host.playerCreature = true;

    // -- the buttons
    host.sentSelections.clear();
    window->OnButtonPressed(window->getButtonNone());
    CHECK(host.sentSelections.size() == 1 && host.sentSelections[0] == std::to_string(bag->getNetworkId().getValue()) + ":", "None: the container id and no object: %s",
          host.sentSelections.empty() ? "-" : host.sentSelections[0].c_str());
    CHECK(window->isCloseNextFrame(), "...and the window closes on the next frame");

    host.sentSelections.clear();
    host.viewer->selected.push_back(items[1]);
    host.viewer->selected.push_back(nullptr);   // a null entry is skipped
    window->OnButtonPressed(window->getButtonSelection());
    CHECK(host.sentSelections.size() == 1 && host.sentSelections[0] == std::to_string(bag->getNetworkId().getValue()) + ":" + std::to_string(items[1]->getNetworkId().getValue()),
          "Selection: the selected object: %s", host.sentSelections.empty() ? "-" : host.sentSelections[0].c_str());

    host.sentSelections.clear();
    window->OnButtonPressed(window->getButtonAll());
    const std::string allIds = std::to_string(items[0]->getNetworkId().getValue()) + "," + std::to_string(items[1]->getNetworkId().getValue()) + "," + std::to_string(items[2]->getNetworkId().getValue());
    CHECK(host.sentSelections.size() == 1 && host.sentSelections[0] == std::to_string(bag->getNetworkId().getValue()) + ":" + allIds, "All: every object of the container: %s",
          host.sentSelections.empty() ? "-" : host.sentSelections[0].c_str());

    // -- the timeout sends the selection (scheme 1)
    host.sentSelections.clear();
    window->update(30.0f);
    CHECK(window->getElapsedSeconds() > 30.0f && !host.sentSelections.empty(), "after 30 seconds update sends the selection");

    // closeNextFrame deactivates the window at once: the buttons above already closed it
    CHECK(!window->isActive() && SwgCuiGroupLootLottery::getOpenWindowCount() == 0 && !host.viewer->mediator->isActive(), "sending closed the window: deactivated, unregistered, the viewer too");
    CHECK(SwgCuiGroupLootLottery::find(bag) == nullptr && SwgCuiGroupLootLottery::canBeManipulated(items[2]), "a closed window is not found and holds nothing back");

    // -- the server closes the lottery: closeFor sends scheme 1 and finds the window by its container
    window->activate(nullptr);
    CHECK(window->isActive() && SwgCuiGroupLootLottery::getOpenWindowCount() == 1, "activated again");
    host.sentSelections.clear();
    CHECK(SwgCuiGroupLootLottery::closeFor(bag) && host.sentSelections.size() == 1, "closeFor sends the selection of the window of this container");
    CHECK(!SwgCuiGroupLootLottery::closeFor(stranger), "...and reports false when no window shows the container");
    CHECK(!window->isActive() && SwgCuiGroupLootLottery::getOpenWindowCount() == 0, "...and the window is closed");
    window->release();
    CuiMediator::garbageCollect(true);

    std::printf("w8_12_lottery_test: %d checks, %d failures\n", nm::checks(), nm::failures());
    return nm::failures() == 0 ? 0 : 1;
}
