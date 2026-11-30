// swgcuitrade_unit_test -- behaviour of the trade library (SwgCuiContainerProviderTrade, SwgCuiTrade, SwgCuiTrade::Panel, SwgCuiResourceSplitter, the factory registration)
// with expectations derived by hand.  The trade manager is
// the real ClientSecureTradeManager (its transceivers drive the windows); the inventory views and the 3D viewer are recording stand-ins.
#include "TestHarness.h"
#include "TradeTestSupport.h"

#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientObjectTemplate.h"
#include "ContainedByProperty.h"
#include "Crc.h"
#include "CuiDragInfo.h"
#include "CuiInventoryManager.h"
#include "CuiManagersHost.h"
#include "CuiMediatorFactory.h"
#include "CuiStringIdsTrade.h"
#include "NetworkIdManager.h"
#include "NoRenderAppearance.h"
#include "ObjectExternals.h"
#include "ObjectNotification.h"
#include "SwgCuiContainerProviderFilter.h"
#include "SwgCuiContainerInterface.h"
#include "SwgCuiContainerProviderTrade.h"
#include "SwgCuiResourceSplitter.h"
#include "SwgCuiTrade.h"
#include "SwgCuiTradePanel.h"
#include "SwgCuiTradeSetup.h"
#include "UIMessage.h"
#include "VolumeContainer.h"
#include "VolumeContainmentProperty.h"

#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>

using namespace TradeTest;
typedef ClientSecureTradeManager CSTM;

namespace
{
    // ---------------------------------------------------------------------------------------------------------------------------------- the object world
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

    int64_t g_nextId = 5000;

    ClientObject *makeObject(bool withAppearance = true)
    {
        ClientObject *o = new ClientObject(new ClientObjectTemplate("object/test/shared_unit.iff"));
        o->setNetworkId(NetworkId(g_nextId++));
        if (!o->getContainedByProperty())
            o->addProperty(*new ContainedByProperty(*o, nullptr));
        o->addProperty(*new VolumeContainmentProperty(*o, 1));
        if (withAppearance)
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
        if (!added)
            std::printf("container add failed, error %d\n", static_cast<int>(error));
        CHECK(added);
    }

    typedef SwgCuiContainerProvider::ObjectWatcherVector Objects;

    std::vector<int64_t> ids(const Objects &objects)
    {
        std::vector<int64_t> r;
        for (size_t i = 0; i < objects.size(); ++i)
            r.push_back(objects[i].getPointer() ? objects[i].getPointer()->getNetworkId().getValue() : -1);
        return r;
    }

    std::vector<int64_t> v(int64_t a = -2, int64_t b = -2, int64_t c = -2, int64_t d = -2)
    {
        std::vector<int64_t> r;
        const int64_t all[] = {a, b, c, d};
        for (int i = 0; i < 4; ++i)
            if (all[i] != -2)
                r.push_back(all[i]);
        return r;
    }

    struct Managers : public CuiManagersHost
    {
        Managers() : playerCreature(nullptr), datapad(nullptr), inventory(nullptr) {}
        const Object *playerCreature, *datapad, *inventory;
        virtual const Object *getPlayerCreatureObject() { return playerCreature; }
        virtual const Object *getCreatureInventory(const Object *) { return inventory; }
        virtual const Object *getCreatureDatapad(const Object *) { return datapad; }
        virtual const Object *getContainedBy(const Object *o) { return o ? SwgCuiContainerInterface::getContainedByObject(*o) : nullptr; }
    };

    struct OnlyEven : public SwgCuiContainerProviderFilter
    {
        virtual bool showObject(const ClientObject &o) const { return (o.getNetworkId().getValue() & 1) == 0; }
    };

    CuiDragInfo dragOf(const ClientObject &o)
    {
        CuiDragInfo di;
        di.type = CuiDragInfoTypes::CDIT_object;
        di.objectId = CachedNetworkId(o.getNetworkId());
        return di;
    }

    // ---------------------------------------------------------------------------------------------------------------------------------- SwgCuiContainerProviderTrade
    void testProvider()
    {
        std::printf("-- SwgCuiContainerProviderTrade\n");
        setupWorld();
        ManagerHost mh;
        CSTM::setHost(&mh);
        CSTM::TestAccess::resetAllForTests();

        ClientObject *a = makeObject();          // 5000: own item
        ClientObject *b = makeObject();          // 5001: partner's item
        ClientObject *c = makeObject();          // 5002: partner's item
        ClientObject *noApp = makeObject(false); // 5003: own item without an appearance (never listed)
        const int64_t ia = a->getNetworkId().getValue(), ib = b->getNetworkId().getValue(), ic = c->getNetworkId().getValue(), inone = noApp->getNetworkId().getValue();
        mh.known.insert(ia); mh.known.insert(ib); mh.known.insert(ic); mh.known.insert(inone);

        SwgCuiContainerProviderTrade self;
        SwgCuiContainerProviderTrade other;
        self.setIsSelf(true);
        other.setIsSelf(false);
        CHECK(self.isContentDirty() && other.isContentDirty());                    // dirty from the start
        Objects out;
        self.getObjectVector(out);
        CHECK(out.empty() && !self.isContentDirty());                              // dirty -> update -> clean
        other.getObjectVector(out);
        CHECK(out.empty() && !other.isContentDirty());

        // AddItem(first = the item is the player's own) dirties the side it belongs to
        CSTM::addItem(a->getNetworkId());                                          // Payload(true, a)
        CHECK(self.isContentDirty() && !other.isContentDirty());
        CSTM::addItem(noApp->getNetworkId());
        CSTM::onAddItem(b->getNetworkId());                                        // Payload(false, b)
        CHECK(other.isContentDirty());
        CSTM::onAddItem(c->getNetworkId());

        self.getObjectVector(out);                                                 // noApp has no appearance, a does
        CHECK(ids(out) == v(ia));
        other.getObjectVector(out);
        CHECK(ids(out) == v(ib, ic));
        CHECK(!self.isContentDirty() && !other.isContentDirty());

        // RemoveItem of the partner's side
        CSTM::onRemoveItem(b->getNetworkId());                                     // Payload(false, b)
        CHECK(other.isContentDirty() && !self.isContentDirty());
        other.getObjectVector(out);
        CHECK(ids(out) == v(ic));                                                  // b is no longer in the trade -> removed, c kept

        // the filter is applied to the objects of the list and to the new ones
        OnlyEven even;
        other.setFilter(&even);
        other.setContentDirty(true);
        other.getObjectVector(out);
        CHECK(ids(out) == v(ic));                                                  // 5002 is even
        CSTM::onAddItem(b->getNetworkId());
        other.getObjectVector(out);
        CHECK(ids(out) == v(ic));                                                  // 5001 is odd: filtered
        other.setFilter(nullptr);
        other.setContentDirty(true);
        other.getObjectVector(out);
        CHECK(ids(out) == v(ic, ib));                                              // the old one stays first, the new one is appended

        // the sorting
        SwgCuiContainerProvider::IntVector sorting;
        sorting.push_back(1);
        sorting.push_back(0);
        other.setObjectSorting(sorting);
        CHECK(other.isContentDirty());
        other.getObjectVector(out);
        CHECK(ids(out) == v(ib, ic));
        sorting.clear();
        sorting.push_back(0);                                                      // wrong size: Warning, no change, not dirty
        other.setObjectSorting(sorting);
        CHECK(!other.isContentDirty());
        sorting.clear();
        sorting.push_back(0);
        sorting.push_back(7);                                                      // bad index: stops without changing the list (and without marking it dirty)
        other.setObjectSorting(sorting);
        CHECK(!other.isContentDirty());
        other.getObjectVector(out);
        CHECK(ids(out) == v(ib, ic));

        // the drag helpers: only the player's own side takes objects that are on the player
        ClientObject *player = makeObject();
        ClientObject *inventory = makeObject();
        VolumeContainer *invContainer = makeContainer(*inventory);
        ClientObject *carried = makeObject();
        put(*invContainer, *carried);
        ClientObject *onGround = makeObject();
        Managers managers;
        managers.playerCreature = player;
        managers.inventory = inventory;
        CuiManagersHost::setHost(&managers);
        mh.known.insert(carried->getNetworkId().getValue());

        bool ok = true;
        CHECK(self.handleDragOver(dragOf(*carried), ok) && ok);                    // true: handled; ok: on the player
        CHECK(self.handleDragOver(dragOf(*onGround), ok) && !ok);
        CHECK(other.handleDragOver(dragOf(*carried), ok) && !ok);                  // the partner's side takes nothing
        CuiDragInfo none;
        ok = true;
        CHECK(self.handleDragOver(none, ok) && !ok);                               // not an object drag
        const int sentBefore = mh.sent;
        CHECK(self.handleDrop(dragOf(*onGround)));
        CHECK(mh.sent == sentBefore);                                              // nothing offered
        CHECK(other.handleDrop(dragOf(*carried)));
        CHECK(mh.sent == sentBefore);
        CHECK(self.handleDrop(dragOf(*carried)));                                  // addItem: AddItemMessage goes out and the item is offered
        CHECK(mh.sent == sentBefore + 1);
        CSTM::CachedNetworkIdVector selfItems, otherItems;
        CSTM::getItems(selfItems, otherItems);
        CHECK(selfItems.size() == 3 && selfItems.back().getNetworkId() == carried->getNetworkId());
        CHECK(!self.handleDragStart(dragOf(*carried)) && !other.handleDragStart(dragOf(*carried)));   // never starts a drag
        CuiManagersHost::setHost(nullptr);
        CSTM::TestAccess::resetAllForTests();
        CSTM::setHost(nullptr);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------- pages
    const char *const kTradeDoc =
        "<Page Name='top' Size='800,600'><Page Name='trade' Size='400,300'><Data Name='CodeData'/>"
        "<Page Name='self' Size='180,200'><Data Name='CodeData'/><Page Name='container'><Page Name='VolumePage'><Icon Name='icon'/></Page></Page><Page Name='info'/>"
        "<Checkbox Name='checkbox'/><Text Name='text'/><Textbox Name='textboxMoney'/></Page>"
        "<Page Name='other' Size='180,200'><Data Name='CodeData'/><Page Name='container'><Page Name='VolumePage'/></Page><Page Name='info'/>"
        "<Checkbox Name='checkbox'/><Text Name='text'/><Textbox Name='textboxMoney'/></Page>"
        "<Button Name='buttonCancel'/><Button Name='buttonOk'/><Text Name='textWaiting'/></Page></Page>";

    const char *const kTradeNoOtherDoc =
        "<Page Name='top' Size='800,600'><Page Name='trade' Size='400,300'><Data Name='CodeData'/>"
        "<Page Name='self' Size='180,200'><Data Name='CodeData'/><Page Name='container'><Page Name='VolumePage'/></Page><Page Name='info'/>"
        "<Checkbox Name='checkbox'/><Text Name='text'/><Textbox Name='textboxMoney'/></Page>"
        "<Button Name='buttonCancel'/><Button Name='buttonOk'/><Text Name='textWaiting'/></Page></Page>";

    std::string localized(const StringId &id) { return N(id.localize()); }

    // ---------------------------------------------------------------------------------------------------------------------------------- SwgCuiTrade + Panel
    void testTrade()
    {
        std::printf("-- SwgCuiTrade and SwgCuiTrade::Panel\n");
        installLocalization();
        TradeHost host;
        host.hasRange = true;
        host.range = 10.0f;
        host.cash = 100;
        host.other.exists = true;
        host.other.name = U("Bob");
        host.other.playerExists = true;
        host.other.distance = 5.0f;
        host.other.appearanceRadius = 1.0f;
        SwgCuiTradeHost::setHost(&host);
        SwgCuiTrade::resetRangeForTests();

        ManagerHost mh;
        mh.known.insert(7001);
        CSTM::setHost(&mh);
        CSTM::TestAccess::resetAllForTests();

        UIPage *page = loadPage(kTradeDoc, "trade");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiTrade *trade = new SwgCuiTrade(*page);
        trade->fetch();

        // ---- the constructor
        CHECK(host.rangeCalls == 1 && host.lastMenuType == 8);                      // RadialMenuManager::getRangeForMenuType(8) once
        CHECK(SwgCuiTrade::getContainerRange() == 15.0f && host.rangeCalls == 1);   // * 1.5, cached
        CHECK(trade->isCloseable());
        CHECK(trade->hasState(CuiMediator::MS_settingsAutoSize) && trade->hasState(CuiMediator::MS_settingsAutoLoc));
        CHECK(trade->getPanelSelf() && trade->getPanelOther());
        CHECK(trade->getPanelSelf()->isSelf() && !trade->getPanelOther()->isSelf());
        CHECK(trade->getPanelSelf()->getCheckbox()->IsEnabled() && trade->getPanelSelf()->getTextboxMoney()->IsEnabled());
        CHECK(!trade->getPanelOther()->getCheckbox()->IsEnabled() && !trade->getPanelOther()->getTextboxMoney()->IsEnabled());
        CHECK(N(trade->getPanelOther()->getCheckbox()->GetText()) == localized(CuiStringIdsTrade::acceptable_other()));
        CHECK(trade->getTextWaiting()->GetFlags() & UIText::F_PreLocalized);
        CHECK(!trade->getTextWaiting()->IsVisible() && trade->getTextWaiting()->GetLocalText().empty());
        CHECK(host.containers.size() == 2 && host.infos.size() == 2);                // once per panel
        CHECK(host.containers[0]->provider == trade->getPanelSelf()->getContainerProvider());
        CHECK(host.containers[1]->provider == trade->getPanelOther()->getContainerProvider());
        CHECK(trade->getPanelSelf()->getContainerProvider()->isSelf() && !trade->getPanelOther()->getContainerProvider()->isSelf());
        CHECK(host.infos[0]->connected == 1 && host.infos[1]->connected == 1);
        CHECK(trade->getPanelSelf()->getColorTextboxMoney().a == trade->getPanelSelf()->getTextboxMoney()->GetTextColor().a);

        // ---- activate: the panels activate, reset() fills the windows from the trade manager
        trade->activate();
        CHECK(trade->isActive() && trade->isUpdating());
        CHECK(host.containers[0]->activated == 1 && host.containers[1]->activated == 1 && host.infos[0]->activated == 1 && host.infos[1]->activated == 1);
        CHECK(N(trade->getPanelSelf()->getText()->GetText()) == "Player");           // setName(player name)
        CHECK(N(trade->getPanelOther()->getText()->GetText()) == "Bob");
        CHECK(N(trade->getPanelSelf()->getTextboxMoney()->GetLocalText()) == "0");
        CHECK(!trade->getPanelSelf()->getCheckbox()->IsChecked() && !trade->getButtonOk()->IsEnabled());   // ok only when both accepted
        CHECK(trade->getPanelSelf()->isMoneyOk());                                   // performActivate: moneyOk = true, 0 <= 100

        // ---- the partner's money and acceptance arrive through the manager's transceivers
        CSTM::onGiveMoney(250);                                                      // GiveMoney
        CHECK(N(trade->getPanelOther()->getTextboxMoney()->GetLocalText()) == "250");
        CHECK(N(trade->getPanelSelf()->getTextboxMoney()->GetLocalText()) == "0");   // the player's own box is not touched
        CSTM::onAcceptTrade(true);                                                   // Accept
        CHECK(trade->getPanelOther()->getCheckbox()->IsChecked());
        CHECK(!trade->getButtonOk()->IsEnabled());                                   // the player has not accepted
        trade->getPanelSelf()->getCheckbox()->SetChecked(true);                      // the user ticks the box -> OnCheckboxSet -> acceptTrade
        bool okSelf = false, okOther = false;
        CSTM::getAccepted(okSelf, okOther);
        CHECK(okSelf && okOther);
        CHECK(trade->getButtonOk()->IsEnabled());                                    // both accepted
        CHECK(mh.sent == 1);                                                         // the AcceptTransactionMessage

        // ---- Ok: verifyTrade and the waiting text
        trade->OnButtonPressed(trade->getButtonOk());
        CHECK(mh.sent == 2);                                                         // VerifyTradeMessage
        CHECK(trade->getTextWaiting()->IsVisible());
        CHECK(N(trade->getTextWaiting()->GetLocalText()) == localized(CuiStringIdsTrade::waiting_complete_prose()));   // the prose carries the partner's name
        CSTM::onAcceptTrade(false);                                                  // the partner changes his mind
        CHECK(!trade->getButtonOk()->IsEnabled() && !trade->getTextWaiting()->IsVisible());   // the waiting text follows

        // the player's money: more than the cash is refused
        UITextbox *money = trade->getPanelSelf()->getTextboxMoney();
        money->SetLocalText(W("50"));
        trade->getPanelSelf()->OnTextboxChanged(money);                              // what the typing sends -> giveMoney
        int ms = 0, mo = 0;
        CSTM::getMoney(ms, mo);
        CHECK(ms == 50 && mo == 250);
        CHECK(trade->getPanelSelf()->isMoneyOk() && trade->getPanelSelf()->getCheckbox()->IsEnabled());
        money->SetLocalText(W("500"));
        trade->getPanelSelf()->OnTextboxChanged(money);
        CSTM::getMoney(ms, mo);
        CHECK(ms == 500);                                                            // the typed value is offered, the test only disables the check box
        CHECK(!trade->getPanelSelf()->isMoneyOk() && !trade->getPanelSelf()->getCheckbox()->IsEnabled() && !trade->getPanelSelf()->getCheckbox()->IsChecked());
        CHECK(host.systemMessages.size() == 1 && N(host.systemMessages[0]) == localized(CuiStringIdsTrade::err_not_enough_money()));   // once
        money->SetLocalText(W("600"));
        trade->getPanelSelf()->OnTextboxChanged(money);
        CHECK(host.systemMessages.size() == 1);                                      // 0xac moneyOk is false: no second message
        const int sentBeforeOk = mh.sent;
        trade->OnButtonPressed(trade->getButtonOk());                                // moneyOk false -> info box, nothing sent
        CHECK(host.infoBoxes.size() == 1 && N(host.infoBoxes[0]) == localized(CuiStringIdsTrade::err_not_enough_money()));
        CHECK(mh.sent == sentBeforeOk);
        host.cash = 1000;                                                            // the balance changes: ClientObject::Messages::CashBalance
        trade->getPanelSelf()->onBalanceChanged(*makeObject());
        CHECK(trade->getPanelSelf()->isMoneyOk() && trade->getPanelSelf()->getCheckbox()->IsEnabled());

        // the double click on an offered object examines it
        {
            UIWidget *volume = dynamic_cast<UIWidget *>(page->GetObjectFromPath("self.container.VolumePage"));
            FakeIcon *icon = dynamic_cast<FakeIcon *>(page->GetObjectFromPath("self.container.VolumePage.icon"));
            CHECK(volume && icon && host.containers[0]->volumePage == volume);
            ClientObject *thing = makeObject();
            icon->object = thing;
            dragOf(*thing).setWidget(*icon);                                         // the icon carries the object (CuiDragInfo::setWidget, the DragType property)
            UIMessage message;
            message.Type = UIMessage::LeftMouseDoubleClick;
            CHECK(trade->getPanelSelf()->OnMessage(icon, message));
            {
                const CuiDragInfo probe(*icon);
                std::printf("   probe: type %d object %p actions %zu parent-is-volume %d\n", static_cast<int>(probe.type), static_cast<void *>(probe.getClientObject()), host.actions.size(), icon->GetParent() == volume);
            }
            CHECK(host.actions.size() == 1 && host.actions[0].first == "examine" && N(host.actions[0].second) == thing->getNetworkId().getValueString());
            message.Type = UIMessage::LeftMouseDown;
            CHECK(trade->getPanelSelf()->OnMessage(icon, message) && host.actions.size() == 1);
        }

        // the range check of update: every 2.4 s; closes when the partner is out of reach or gone
        trade->update(1.0f);
        host.other.distance = 18.0f;
        host.other.appearanceRadius = 3.0f;                                          // 18 - 3 = 15, not beyond the range 15
        trade->update(1.5f);                                                         // 2.5 > 2.4: checked
        CHECK(trade->isActive() && host.systemMessages.size() == 1);
        host.other.distance = 18.5f;                                                 // 15.5 > 15
        trade->update(2.5f);
        CHECK(!trade->isActive());
        CHECK(host.systemMessages.size() == 2 && N(host.systemMessages[1]) == localized(CuiStringIdsTrade::out_of_range_prose()));
        CHECK(host.infoBoxes.size() == 2 && N(host.infoBoxes[1]) == localized(CuiStringIdsTrade::aborted()));   // closeThroughWorkspace -> close -> abortTrade -> onAbort

        // ---- the partner vanishes: target_lost
        host.other.distance = 5.0f;
        trade->activate();
        host.other.exists = false;
        trade->update(2.5f);
        CHECK(!trade->isActive() && host.systemMessages.size() == 3 && N(host.systemMessages[2]) == localized(CuiStringIdsTrade::target_lost()));
        host.other.exists = true;

        // ---- Cancel: abortTrade (the AbortTradeMessage), the abort transceiver closes the window with the info box
        trade->activate();
        const size_t boxes = host.infoBoxes.size();
        const int sent = mh.sent;
        trade->OnButtonPressed(trade->getButtonCancel());                            // close
        CHECK(!trade->isActive() && mh.sent == sent + 1 && host.infoBoxes.size() == boxes + 1);

        // ---- the trade completes: the system message "complete"
        trade->activate();
        const size_t messages = host.systemMessages.size();
        CSTM::onTradeComplete();                                                     // Complete: the window closes and the system message is shown
        CHECK(!trade->isActive() && host.systemMessages.size() == messages + 1 && N(host.systemMessages.back()) == localized(CuiStringIdsTrade::complete()));

        // ---- deactivating disconnects: later messages change nothing
        const size_t boxesAfter = host.infoBoxes.size();
        CSTM::onAbortTrade();
        CHECK(host.infoBoxes.size() == boxesAfter);
        CHECK(host.containers[0]->deactivated >= 1 && host.infos[0]->deactivated >= 1);

        trade->release();
        CuiMediator::garbageCollect(true);
        CSTM::TestAccess::resetAllForTests();
        CSTM::setHost(nullptr);
        SwgCuiTradeHost::setHost(nullptr);
    }

    void testTradeWithoutOther()
    {
        std::printf("-- SwgCuiTrade without the \"other\" page\n");
        installLocalization();
        TradeHost host;
        host.hasRange = true;
        host.range = 4.0f;
        SwgCuiTradeHost::setHost(&host);
        SwgCuiTrade::resetRangeForTests();
        ManagerHost mh;
        CSTM::setHost(&mh);
        CSTM::TestAccess::resetAllForTests();

        UIPage *page = loadPage(kTradeNoOtherDoc, "trade");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiTrade *trade = new SwgCuiTrade(*page);
        trade->fetch();
        CHECK(trade->getPanelSelf() && !trade->getPanelOther());                    // "other" is optional
        CHECK(SwgCuiTrade::getContainerRange() == 6.0f);
        trade->activate();                                                           // reset() must cope with the missing panel
        CSTM::onGiveMoney(5);
        CSTM::onAcceptTrade(true);
        CHECK(trade->isActive());
        trade->deactivate();
        trade->release();
        CuiMediator::garbageCollect(true);
        CSTM::TestAccess::resetAllForTests();
        CSTM::setHost(nullptr);
        SwgCuiTradeHost::setHost(nullptr);
    }

    // fld dt; fadd [+0x9c]; fst [+0x9c]; fcomp dword (2.4f) -- the test compares the REGISTER sum.  2.0f + (2.4f - 2 + 2^-25) is exactly
    // 2.4f + 2^-25: at PC_53 the register keeps it (> 2.4f: the range check runs and the partner is gone -> the window closes); at PC_24 (retail) the
    // fadd rounds it to 2.4f (not > 2.4f: nothing happens).  A float accumulator would give "nothing happens" at both settings.
#if defined(_M_IX86)
    bool timerFires(bool pc24)
    {
        TradeHost host;
        host.hasRange = true;
        host.range = 10.0f;
        host.other.exists = false;                                                   // a check closes the window (target_lost)
        SwgCuiTradeHost::setHost(&host);
        SwgCuiTrade::resetRangeForTests();
        ManagerHost mh;
        CSTM::setHost(&mh);
        CSTM::TestAccess::resetAllForTests();
        UIPage *page = loadPage(kTradeDoc, "trade");
        CHECK(page != nullptr);
        bool fired = false;
        if (page)
        {
            SwgCuiTrade *trade = new SwgCuiTrade(*page);
            trade->fetch();
            trade->activate();
            const float dt = static_cast<float>(std::ldexp(13421777.0, -25));        // 0.400000125169754 = (2.4f - 2) + 2^-25, exact in a float
            unsigned int saved = 0;
            _controlfp_s(&saved, 0, 0);
            unsigned int dummy = 0;
            _controlfp_s(&dummy, pc24 ? _PC_24 : _PC_53, _MCW_PC);
            trade->update(2.0f);
            const bool afterFirst = trade->isActive();
            trade->update(dt);
            _controlfp_s(&dummy, saved & _MCW_PC, _MCW_PC);
            CHECK(afterFirst);
            fired = !trade->isActive();
            if (trade->isActive())
                trade->deactivate();
            trade->release();
            CuiMediator::garbageCollect(true);
        }
        CSTM::TestAccess::resetAllForTests();
        CSTM::setHost(nullptr);
        SwgCuiTradeHost::setHost(nullptr);
        return fired;
    }
#endif

    void testUpdateTimerPrecision()
    {
        std::printf("-- SwgCuiTrade::update timer at the x87 precision control\n");
        installLocalization();
#if defined(_M_IX86)
        CHECK(timerFires(false));                                                    // PC_53: 2.4f + 2^-25 > 2.4f
        CHECK(!timerFires(true));                                                    // PC_24: rounds to 2.4f
#else
        std::printf("   (x87 precision control only on x86: skipped)\n");
#endif
    }

    void testRangeFailure()
    {
        std::printf("-- SwgCuiTrade without a trade range\n");
        installLocalization();
        TradeHost host;
        host.hasRange = false;
        SwgCuiTradeHost::setHost(&host);
        SwgCuiTrade::resetRangeForTests();
        CHECK(SwgCuiTrade::getContainerRange() == 0.0f && host.rangeCalls == 1);     // the file static stays 0 (the original only warns)
        CHECK(SwgCuiTrade::getContainerRange() == 0.0f && host.rangeCalls == 1);     // and is not asked again
        SwgCuiTradeHost::setHost(nullptr);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------- SwgCuiResourceSplitter
    const char *const kSplitDoc =
        "<Page Name='top' Size='800,600'><Page Name='split' Size='300,200'><Data Name='CodeData'/>"
        "<Textbox Name='textboxAmount'/><Text Name='max'/><Sliderbar Name='slider'/><Button Name='buttonOk'/><Button Name='buttonCancel'/><Text Name='textName'/>"
        "<Viewer Name='viewer'/></Page></Page>";
    const char *const kSplitNoViewerDoc =
        "<Page Name='top' Size='800,600'><Page Name='split' Size='300,200'><Data Name='CodeData'/>"
        "<Textbox Name='textboxAmount'/><Text Name='max'/><Sliderbar Name='slider'/><Button Name='buttonOk'/><Button Name='buttonCancel'/><Text Name='textName'/></Page></Page>";

    SwgCuiTradeHost::SplitSource resource(int quantity, int64_t type)
    {
        SwgCuiTradeHost::SplitSource s;
        s.kind = SwgCuiTradeHost::SplitSource::K_resourceContainer;
        s.quantity = quantity;
        s.resourceType = NetworkId(type);
        s.object = reinterpret_cast<Object *>(static_cast<uintptr_t>(0x1000 + quantity));
        return s;
    }

    void testSplitter()
    {
        std::printf("-- SwgCuiResourceSplitter\n");
        installLocalization();
        TradeHost host;
        SwgCuiTradeHost::setHost(&host);

        UIPage *page = loadPage(kSplitDoc, "split");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiResourceSplitter *splitter = new SwgCuiResourceSplitter(*page);
        splitter->fetch();

        // ---- the constructor: states and the viewer set-up in the original order
        CHECK(splitter->isCloseable() && splitter->isCloseDeactivates());           // setState(4), setState(0x4000)
        CHECK(splitter->getInitializePending());
        CHECK(splitter->getNameText()->GetFlags() & UIText::F_PreLocalized);
        FakeViewer *viewer = dynamic_cast<FakeViewer *>(splitter->getViewer() ? &splitter->getViewer()->widget() : nullptr);
        CHECK(viewer != nullptr);
        if (viewer)
        {
            const char *const expected[] = {"lodBias:200", "autoZoomOutOnly:0", "zoomInWhileTurn:0", "alterObjects:0", "lookAtCenter:1", "dragYawOk:1", "paused:0", "rotateSpeed:100",
                                            "forceTarget:0", "transformToObj:1", "lodBias:300", "lodBiasOverride:1"};
            std::vector<std::string> want(expected, expected + sizeof(expected) / sizeof(expected[0]));
            CHECK(viewer->log == want);
            std::printf("   viewer: dragable %d ctx(true) %d ctx(false) %d\n", viewer->IsDragable(), viewer->IsContextCapable(true), viewer->IsContextCapable(false));
            CHECK(!viewer->IsDragable() && viewer->IsContextCapable(false));   // SetDragable(0), SetContextCapable(true, primary = false): the ALTERNATE context flag
            CHECK(N(viewer->GetLocalTooltip()) == localized(StringId("ui", "tooltip_viewer_3d_controls")));
        }

        // onSplitContainer: a container with a quantity below 2 (or none) closes the dialog
        const NetworkId inventoryId(900), containerId(901);
        host.splitSources[901] = resource(1, 77);
        splitter->activate();                                                        // initialize pending
        CHECK(splitter->isActive());
        CHECK(N(splitter->getAmountTextbox()->GetLocalText()) == "1" && N(splitter->getMaxText()->GetLocalText()).empty());   // no container yet: initialize only fills the amount
        splitter->onSplitContainer(CuiInventoryManager::Messages::SplitContainer::Payload(inventoryId, containerId));
        CHECK(!splitter->isActive());                                                // quantity 1: deactivate
        CHECK(splitter->getInventoryNetworkId() == inventoryId && splitter->getContainerNetworkId() == containerId);   // +0xa0 / +0xa8
        splitter->onSplitContainer(CuiInventoryManager::Messages::SplitContainer::Payload(inventoryId, NetworkId(555)));   // unknown object
        CHECK(!splitter->isActive());

        // ---- a resource container of 10 units, the dialog is not active: the slider and the name are set, initialize waits for the activation
        host.resourceLabels[77] = U("Iron");
        host.splitSources[901] = resource(10, 77);
        splitter->onSplitContainer(CuiInventoryManager::Messages::SplitContainer::Payload(inventoryId, containerId));
        UISliderbar *slider = splitter->getSlider();
        CHECK(slider->GetLowerLimit() == 1 && slider->GetUpperLimit() == 9 && slider->GetValue() == 1);
        CHECK(N(splitter->getNameText()->GetLocalText()) == "Iron");
        CHECK(viewer && viewer->object == reinterpret_cast<Object *>(static_cast<uintptr_t>(0x100a)));
        CHECK(splitter->getInitializePending());   // initialize never clears the flag in the original (does not write +0xb4)
        splitter->activate();                                                        // initialize
        CHECK(N(splitter->getAmountTextbox()->GetLocalText()) == "1" && N(splitter->getMaxText()->GetLocalText()) == "9");   // max = quantity - 1

        // the slider drives the amount box
        slider->SetValue(4, false);
        splitter->OnSliderbarChanged(slider);
        CHECK(N(splitter->getAmountTextbox()->GetLocalText()) == "4");
        splitter->OnSliderbarChanged(splitter->getOkButton());                       // another widget: nothing
        CHECK(N(splitter->getAmountTextbox()->GetLocalText()) == "4");

        // Ok: requestSplit = ClientCommandQueue::enqueueCommand(hash, container, "<amount> <inventory> -1 0 0 0")
        splitter->OnButtonPressed(splitter->getOkButton());
        CHECK(host.splitCommands == 1);
        CHECK(host.splitCommandHash == Crc::normalizeAndCalculate("resourceContainerSplit") && host.splitTarget == containerId);
        CHECK(N(host.splitParams) == "4 " + inventoryId.getValueString() + " -1 0 0 0");
        CHECK(!splitter->isActive());                                                // and the dialog closes

        // ---- clamping of the typed amount: above the upper limit -> the limit; zero, negative, empty -> nothing
        splitter->activate();
        splitter->getAmountTextbox()->SetLocalText(W("12345"));
        splitter->requestSplit();
        CHECK(host.splitCommands == 2 && N(host.splitParams) == "9 " + inventoryId.getValueString() + " -1 0 0 0");
        splitter->getAmountTextbox()->SetLocalText(W("0"));
        splitter->requestSplit();
        splitter->getAmountTextbox()->SetLocalText(W("-3"));
        splitter->requestSplit();
        splitter->getAmountTextbox()->SetLocalText(W(""));
        splitter->requestSplit();
        CHECK(host.splitCommands == 2);
        splitter->getAmountTextbox()->SetLocalText(W("1"));
        splitter->requestSplit();
        CHECK(host.splitCommands == 3 && N(host.splitParams) == "1 " + inventoryId.getValueString() + " -1 0 0 0");

        // Enter in the amount box splits and closes, any other key / widget is ignored
        splitter->getAmountTextbox()->SetLocalText(W("3"));
        UIMessage key;
        key.Type = UIMessage::KeyDown;
        key.Keystroke = UIMessage::Enter;
        CHECK(splitter->OnMessage(splitter->getOkButton(), key));                    // wrong widget: true, nothing
        CHECK(host.splitCommands == 3);
        CHECK(!splitter->OnMessage(splitter->getAmountTextbox(), key));              // false = handled
        CHECK(host.splitCommands == 4 && N(host.splitParams) == "3 " + inventoryId.getValueString() + " -1 0 0 0" && !splitter->isActive());
        key.Type = UIMessage::KeyUp;
        splitter->activate();
        CHECK(splitter->OnMessage(splitter->getAmountTextbox(), key) && host.splitCommands == 4 && splitter->isActive());

        // ---- Cancel
        splitter->OnButtonPressed(splitter->getCancelButton());
        CHECK(!splitter->isActive() && host.splitCommands == 4);

        // ---- a factory crate: the other command, its own name or the name of its contents
        SwgCuiTradeHost::SplitSource crate;
        crate.kind = SwgCuiTradeHost::SplitSource::K_factoryCrate;
        crate.quantity = 25;
        crate.name = U("Crate");
        crate.hasContained = true;
        crate.containedName = U("Pistol");
        host.splitSources[902] = crate;
        splitter->onSplitContainer(CuiInventoryManager::Messages::SplitContainer::Payload(inventoryId, NetworkId(902)));
        CHECK(N(splitter->getNameText()->GetLocalText()) == "Pistol" && slider->GetUpperLimit() == 24);
        splitter->activate();
        CHECK(N(splitter->getMaxText()->GetLocalText()) == "24");
        splitter->getAmountTextbox()->SetLocalText(W("5"));
        splitter->requestSplit();
        CHECK(host.splitCommands == 5 && host.splitCommandHash == Crc::normalizeAndCalculate("factoryCrateSplit") && host.splitTarget == NetworkId(902));
        CHECK(host.splitCommandHash != Crc::normalizeAndCalculate("resourceContainerSplit"));
        crate.hasContained = false;
        host.splitSources[902] = crate;
        splitter->onSplitContainer(CuiInventoryManager::Messages::SplitContainer::Payload(inventoryId, NetworkId(902)));
        CHECK(N(splitter->getNameText()->GetLocalText()) == "Crate");
        CHECK(splitter->isActive());                                                 // active: initialize() ran at once

        splitter->deactivate();
        splitter->release();
        CuiMediator::garbageCollect(true);
        SwgCuiTradeHost::setHost(nullptr);
    }

    void testSplitterWithoutViewer()
    {
        std::printf("-- SwgCuiResourceSplitter without a viewer widget\n");
        installLocalization();
        TradeHost host;
        SwgCuiTradeHost::setHost(&host);
        UIPage *page = loadPage(kSplitNoViewerDoc, "split");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiResourceSplitter *splitter = new SwgCuiResourceSplitter(*page);
        splitter->fetch();
        CHECK(splitter->getViewer() == nullptr);                                     // "viewer" is optional
        host.splitSources[901] = resource(3, 5);
        splitter->onSplitContainer(CuiInventoryManager::Messages::SplitContainer::Payload(NetworkId(900), NetworkId(901)));
        CHECK(splitter->getSlider()->GetUpperLimit() == 2);
        splitter->release();
        CuiMediator::garbageCollect(true);
        SwgCuiTradeHost::setHost(nullptr);
    }

    void testSetup()
    {
        std::printf("-- the factory registrations\n");
        CuiMediatorFactory::install();
        CHECK(!CuiMediatorFactory::findConstructor("WS_Trade") && !CuiMediatorFactory::findConstructor("ResourceSplitter"));
        SwgCuiTradeSetup::installMediators();
        CuiMediatorFactory::ConstructorBase *trade = CuiMediatorFactory::findConstructor("WS_Trade");
        CuiMediatorFactory::ConstructorBase *split = CuiMediatorFactory::findConstructor("ResourceSplitter");
        CHECK(trade && split);
        if (trade && split)
        {
            CHECK(trade->isDuplicateOnly() && !split->isDuplicateOnly());
            CHECK(trade->getTypeId() == typeid(SwgCuiTrade) && split->getTypeId() == typeid(SwgCuiResourceSplitter));
        }
        SwgCuiTradeSetup::installMediators();                                        // idempotent
        CHECK(CuiMediatorFactory::findConstructor("WS_Trade") == trade);
        CuiMediatorFactory::remove();
    }
}

int main()
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    testProvider();
    testTrade();
    testTradeWithoutOther();
    testUpdateTimerPrecision();
    testRangeFailure();
    testSplitter();
    testSplitterWithoutViewer();
    testSetup();
    std::printf("swgcuitrade_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
