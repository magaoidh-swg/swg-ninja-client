// combathud_unit_test -- behaviour of the combat HUD (SwgCuiNetStatus, SwgCuiIncap, SwgCuiSystemMessage, SwgCuiTargets, SwgCuiCombatQueue, the network
// throughput sample, the factory registration) with expectations derived by hand from the behaviour of the original.
// No client install needed.
#include "TestHarness.h"
#include "CombatHudTestSupport.h"

#include "CombatHudNetStats.h"
#include "CombatHudSetup.h"
#include "CuiLoginManager.h"
#include "CuiMediatorFactory.h"
#include "CuiSystemMessageManager.h"
#include "AllTargetsMath.h"
#include "SwgCuiAllTargets.h"
#include "SwgCuiCombatQueue.h"
#include "SwgCuiIncap.h"
#include "SwgCuiNetStatus.h"
#include "SwgCuiSystemMessage.h"
#include "SwgCuiTargets.h"
#include "SwgCuiLoginHost.h"

#include "ClientCommandQueue.h"
#include "Command.h"
#include "CuiWorkspaceIcon.h"
#include "UIMenuContext.h"
#include "UIMessage.h"
#include "UIPopupMenu.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

using namespace CombatHudTest;

namespace
{
    bool near(float a, float b) { return std::fabs(a - b) < 1e-4f; }

    // ------------------------------------------------------------------------------------------------------------------------------- NetStats
    int g_recvC = 0, g_recvU = 0, g_sendC = 0, g_sendU = 0;
    int srcRecvC() { return g_recvC; }
    int srcRecvU() { return g_recvU; }
    int srcSendC() { return g_sendC; }
    int srcSendU() { return g_sendU; }

    void testNetStats()
    {
        std::printf("-- NetStats\n");
        CombatHud::NetStats::reset();
        CombatHud::NetStats::Source src = { srcRecvC, srcRecvU, srcSendC, srcSendU };
        CombatHud::NetStats::setSource(&src);
        g_recvC = 2048; g_recvU = 4096; g_sendC = 1024; g_sendU = 3000;
        CombatHud::NetStats::update(0.5f);
        CHECK_EQ(CombatHud::NetStats::getRecvBytesPerSecond(), 0);            // not yet a second
        CombatHud::NetStats::update(0.5f);
        CHECK_EQ(CombatHud::NetStats::getRecvBytesPerSecond(), 0);            // exactly 1.0 does not sample (fcomp, test ah,0x41)
        CombatHud::NetStats::update(0.1f);                                    // 1.1: sample
        CHECK_EQ(CombatHud::NetStats::getRecvBytesPerSecond(), static_cast<int>(2048.0f / 1.1f));
        CHECK_EQ(CombatHud::NetStats::getSendBytesPerSecond(), static_cast<int>(1024.0f / 1.1f));
        CHECK_EQ(CombatHud::NetStats::getRecvUncompressedBytesPerSecond(), static_cast<int>(4096.0f / 1.1f));
        CHECK_EQ(CombatHud::NetStats::getSendUncompressedBytesPerSecond(), static_cast<int>(3000.0f / 1.1f));
        g_recvC = 2048 + 3000;
        CombatHud::NetStats::update(1.5f);                                    // the timer was reset to 0
        CHECK_EQ(CombatHud::NetStats::getRecvBytesPerSecond(), static_cast<int>(3000.0f / 1.5f));
        CHECK_EQ(CombatHud::NetStats::getSendBytesPerSecond(), 0);            // nothing sent since the last sample
        CombatHud::NetStats::reset();
        CHECK_EQ(CombatHud::NetStats::getRecvBytesPerSecond(), 0);
    }

    // ------------------------------------------------------------------------------------------------------------------------------- SwgCuiNetStatus
    const char *const kNetDoc =
        "<Page Name='top' Size='800,600'><Page Name='net' Size='200,100'><Data Name='CodeData'/>"
        "<Text Name='textPing'/><Text Name='textPacketLoss'/><Text Name='textBandwidth'/><Text Name='textFps'/></Page></Page>";

    void testNetStatus()
    {
        std::printf("-- SwgCuiNetStatus\n");
        World world;
        installWorld(world);
        CombatHud::NetStats::reset();
        UIPage *page = loadPage(kNetDoc, "net");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiNetStatus *mediator = new SwgCuiNetStatus(*page);
        mediator->fetch();
        CHECK(mediator->getTextPing() && mediator->getTextPacketLoss() && mediator->getTextBandwidth() && mediator->getTextFps());
        CHECK((mediator->getTextPing()->GetFlags() & UIText::F_PreLocalized) != 0);
        CHECK((mediator->getTextFps()->GetFlags() & UIText::F_PreLocalized) != 0);
        CHECK(mediator->isStickyVisible());
        CHECK(mediator->isCloseable());
        CHECK(mediator->isCloseDeactivates());

        // performActivate / performDeactivate: opening the window turns its per-frame update on and clears the page's
        // design-time texts (without that the window kept showing "35000" / "88%" / "0.0/0.0" / "500")
        CHECK(!mediator->isUpdating());
        mediator->getTextPing()->SetLocalText(UIUnicode::narrowToWide("35000"));
        mediator->getTextPacketLoss()->SetLocalText(UIUnicode::narrowToWide("88%"));
        mediator->getTextBandwidth()->SetLocalText(UIUnicode::narrowToWide("0.0/0.0"));
        mediator->getTextFps()->SetLocalText(UIUnicode::narrowToWide("500"));
        mediator->activate();
        CHECK(mediator->isUpdating());
        CHECK(mediator->getTextPing()->GetLocalText().empty());
        CHECK(mediator->getTextPacketLoss()->GetLocalText().empty());
        CHECK(mediator->getTextBandwidth()->GetLocalText().empty());
        CHECK_EQ(N(mediator->getTextFps()->GetLocalText()), std::string("500"));     // the original leaves the fps text to update()
        mediator->deactivate();
        CHECK(!mediator->isUpdating());
        mediator->getTextFps()->SetLocalText(UIString());

        // no connection: the ping and loss texts stay untouched, the frame rate shows (0 without a running clock)
        CuiLoginManager::install();
        mediator->update(0.1f);
        CHECK(mediator->getTextFps()->GetLocalText().empty());               // 0.1 < 0.3
        mediator->update(0.25f);                                              // 0.35 >= 0.3
        CHECK_EQ(N(mediator->getTextFps()->GetLocalText()), std::string("0"));
        CHECK(mediator->getTextPing()->GetLocalText().empty());

        // the throughput text
        CombatHud::NetStats::Source src = { srcRecvC, srcRecvU, srcSendC, srcSendU };
        CombatHud::NetStats::setSource(&src);
        g_recvC = 5120; g_sendC = 2048; g_recvU = g_sendU = 0;
        CombatHud::NetStats::update(1.5f);                                    // 3413 and 1365 bytes per second
        mediator->update(0.0f);
        CHECK_EQ(N(mediator->getTextBandwidth()->GetLocalText()), std::string("3.3/1.3"));

        // a connected cluster: ping and packet loss
        SwgCuiLoginHost::reset();
        SwgCuiLoginHost::services().getSinglePlayer = []() { return true; };
        int seq = 0;
        SwgCuiLoginHost::services().random = [&seq]() { return seq++; };
        CuiLoginManager::createSimulatedClusters();
        CuiLoginManager::ClusterInfo *cluster = CuiLoginManager::findClusterInfo(4);
        CHECK(cluster != nullptr);
        if (cluster)
        {
            CuiLoginManager::connectToCluster(*cluster);
            const uint32_t token = cluster->ping.startPing(1000);
            cluster->ping.recordResponse(token, 1050);
            mediator->update(0.35f);
            CHECK_EQ(N(mediator->getTextPing()->GetLocalText()), std::string(" 50"));
            CHECK_EQ(N(mediator->getTextPacketLoss()->GetLocalText()), std::string("  0%"));
            // a lost ping: one of two answered -> 50 %
            const uint32_t second = cluster->ping.startPing(2000);
            (void)second;
            cluster->ping.startPing(3000);                                    // the newest one may still be on its way
            mediator->update(0.35f);
            CHECK_EQ(N(mediator->getTextPacketLoss()->GetLocalText()), std::string(" 34%"));        // 2 of 3 count (the newest may still be on its way): ratio 0.666 -> 100 - 66
            // the connection goes away: both texts are emptied once
            CuiLoginManager::disconnectFromCluster();
            mediator->update(0.35f);
            CHECK(mediator->getTextPing()->GetLocalText().empty());
            CHECK(mediator->getTextPacketLoss()->GetLocalText().empty());
        }
        CuiLoginManager::remove();
        SwgCuiLoginHost::reset();
        CombatHud::NetStats::reset();
        mediator->release();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
    }

    // ------------------------------------------------------------------------------------------------------------------------------- SwgCuiIncap
    const char *const kIncapDoc =
        "<Page Name='top' Size='800,600'><Page Name='incap' Size='200,40'><Data Name='CodeData' valueBar='bar.valueBar'/>"
        "<Text Name='text'/><Page Name='bar' Size='100,10'><Page Name='valueBar' Size='100,10'/></Page></Page></Page>";

    void testIncap()
    {
        std::printf("-- SwgCuiIncap\n");
        World world;
        installWorld(world);
        UIPage *page = loadPage(kIncapDoc, "incap");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiIncap *incap = new SwgCuiIncap(*page);
        incap->fetch();
        CHECK(incap->getText() && incap->getValueBar());
        CHECK(incap->isUpdating());                                           // setIsUpdating(true) in the constructor
        CHECK((incap->getText()->GetFlags() & UIText::F_PreLocalized) != 0);
        CHECK(!incap->isActive());

        incap->update(0.1f);                                                  // not incapacitated: nothing
        CHECK(!incap->isActive());
        world.incapacitated = true;
        world.incapCount = 10;
        incap->update(0.5f);
        CHECK(incap->isActive());
        CHECK_EQ(N(incap->getText()->GetLocalText()), std::string("Incapacitation Time: 10"));
        CHECK_EQ(incap->getTotal(), 10);
        CHECK_EQ(incap->getShownSeconds(), 10);
        CHECK_EQ(static_cast<int>(incap->getValueBar()->GetWidth()), 100);    // 100 * 10 / 10
        incap->update(0.6f);                                                  // elapsed 0.6: nothing changes
        CHECK_EQ(incap->getShownSeconds(), 10);
        incap->update(0.6f);                                                  // elapsed 1.2 -> remaining 9
        CHECK_EQ(N(incap->getText()->GetLocalText()), std::string("Incapacitation Time: 9"));
        CHECK_EQ(static_cast<int>(incap->getValueBar()->GetWidth()), 90);
        world.incapCount = 20;                                                // a new, longer incapacitation restarts the countdown
        incap->update(0.1f);
        CHECK_EQ(incap->getShownSeconds(), 20);
        CHECK_EQ(incap->getTotal(), 20);
        CHECK_EQ(static_cast<int>(incap->getValueBar()->GetWidth()), 100);
        world.incapCount = 1;                                                 // shorter: the bar scale stays 20
        incap->update(0.1f);
        CHECK_EQ(incap->getShownSeconds(), 1);
        CHECK_EQ(incap->getTotal(), 20);
        CHECK_EQ(static_cast<int>(incap->getValueBar()->GetWidth()), 5);      // 100 * 1 / 20
        incap->update(5.0f);                                                  // elapsed 5 > 1: the remaining time clamps at 0
        CHECK_EQ(incap->getShownSeconds(), 0);
        CHECK_EQ(static_cast<int>(incap->getValueBar()->GetWidth()), 0);
        world.incapacitated = false;
        incap->update(0.1f);
        CHECK(!incap->isActive());
        world.playerCreature = false;
        incap->update(0.1f);                                                  // no player creature: nothing at all
        incap->release();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
    }

    // ------------------------------------------------------------------------------------------------------------------------------- SwgCuiSystemMessage
    const char *const kSysDoc =
        "<Page Name='top' Size='800,600'><Page Name='sys' Size='400,200'><Data Name='CodeData'/>"
        "<Composite Name='composite' Size='400,200'/><Text Name='sampleText' Size='300,20'/></Page></Page>";

    std::string firstLineText(SwgCuiSystemMessage &m)
    {
        const UIBaseObject::UIObjectList &children = m.getComposite()->GetChildrenRef();
        if (children.empty())
            return "<none>";
        return N(static_cast<UIText *>(children.front())->GetText());
    }

    void testSystemMessage()
    {
        std::printf("-- SwgCuiSystemMessage\n");
        World world;
        installWorld(world);
        UIPage *page = loadPage(kSysDoc, "sys");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiSystemMessage *sys = new SwgCuiSystemMessage(*page, SwgCuiSystemMessage::M_normal);
        sys->fetch();
        CHECK(sys->getComposite() && sys->getSampleText());
        CHECK(!sys->getSampleText()->IsVisible());
        CHECK((sys->getSampleText()->GetFlags() & UIText::F_PreLocalized) == 0);
        CHECK(sys->getComposite()->GetChildrenRef().empty());

        CuiSystemMessageManagerData data(0, U("hi"), Unicode::String());
        data.translated = U("Hello there");
        sys->onSystemMessage(data);
        CHECK_EQ(sys->getComposite()->GetChildrenRef().size(), static_cast<size_t>(1));
        CHECK(firstLineText(*sys).find("Hello there") != std::string::npos);
        UIText *line = static_cast<UIText *>(sys->getComposite()->GetChildrenRef().front());
        CHECK(line->IsVisible());
        CHECK(line->IsEnabled());
        CHECK(near(line->GetOpacity(), 0.0f));
        CHECK((line->GetFlags() & UIText::F_TextUnroll) != 0);
        CHECK((line->GetFlags() & UIText::F_TextUnrollOnce) != 0);
        CHECK(near(sys->getNextTime(), 100.0f + 2.0f * 4.0f));               // now + duration * 4 (mode 0)
        CHECK(sys->isUpdating());
        CHECK(sys->getDirty());

        // the second message while one is shown does not move the timer
        world.now = 101.0f;
        data.translated = U("Second");
        sys->onSystemMessage(data);
        CHECK_EQ(sys->getComposite()->GetChildrenRef().size(), static_cast<size_t>(2));
        CHECK(near(sys->getNextTime(), 108.0f));

        // filters: chat box only, preferences off, the other instance, no player
        CuiSystemMessageManagerData boxOnly(CuiSystemMessageManagerData::F_chatBoxOnly, U("x"), Unicode::String());
        boxOnly.translated = U("hidden");
        sys->onSystemMessage(boxOnly);
        world.showSystemMessages = false;
        sys->onSystemMessage(data);
        world.showSystemMessages = true;
        world.player = false;
        sys->onSystemMessage(data);
        world.player = true;
        world.newbieHall = true;                                              // inside the starting hall only the mode 1 instance shows messages
        sys->onSystemMessage(data);
        CHECK_EQ(sys->getComposite()->GetChildrenRef().size(), static_cast<size_t>(2));
        world.newbieHall = false;

        // expiry: at 109 the first line starts its fade-out (disabled), the next step removes it (its opacity is 0)
        world.now = 107.0f;
        sys->step();
        CHECK(line->IsEnabled());                                             // before the time
        world.now = 109.0f;
        sys->step();
        CHECK(!line->IsEnabled());
        sys->step();
        CHECK_EQ(sys->getComposite()->GetChildrenRef().size(), static_cast<size_t>(1));
        CHECK(near(sys->getNextTime(), 109.0f + 8.0f));
        world.now = 118.0f;
        sys->step();
        sys->step();
        CHECK(sys->getComposite()->GetChildrenRef().empty());
        CHECK(!sys->isUpdating());                                            // nothing left to expire

        // activation marks the page dirty and only updates while lines exist
        sys->activate(nullptr);
        CHECK(sys->getDirty());
        CHECK(!sys->isUpdating());
        sys->deactivate();
        CHECK(!page->IsEnabled());

        // the newbie hall instance
        UIPage *page2 = loadPage(kSysDoc, "sys");
        SwgCuiSystemMessage *noob = new SwgCuiSystemMessage(*page2, SwgCuiSystemMessage::M_newbieHall);
        noob->fetch();
        world.newbieHall = true;
        data.translated = U("Welcome");
        noob->onSystemMessage(data);
        CHECK_EQ(noob->getComposite()->GetChildrenRef().size(), static_cast<size_t>(1));
        CHECK(near(noob->getNextTime(), 118.0f + 2.0f * 6.0f));              // the hall instance keeps the line six durations
        sys->onSystemMessage(data);                                           // the normal one ignores it now
        CHECK(sys->getComposite()->GetChildrenRef().empty());
        noob->release();

        // the real CuiSystemMessageManager reaches the mediator through the global Received transceiver
        world.newbieHall = false;
        CuiSystemMessageManager::install();
        CuiSystemMessageManager::sendFakeSystemMessage(U("from the manager"), false);
        CHECK_EQ(sys->getComposite()->GetChildrenRef().size(), static_cast<size_t>(1));
        CuiSystemMessageManager::sendFakeSystemMessage(U("box only"), true);
        CHECK_EQ(sys->getComposite()->GetChildrenRef().size(), static_cast<size_t>(1));
        CuiSystemMessageManager::remove();
        sys->release();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
    }

    // ------------------------------------------------------------------------------------------------------------------------------- SwgCuiTargets
    const char *const kTargetsDoc =
        "<Page Name='top' Size='800,600'><Page Name='targets' Size='200,100'><Data Name='CodeData'/>"
        "<Button Name='buttoncollapse'/><Button Name='buttonexpand' Visible='false'/><Page Name='pagetoggle'/><Page Name='pagestatus'/></Page></Page>";

    CombatHud::ObjectFacts creatureFacts(bool dead = false, bool invulnerable = false)
    {
        CombatHud::ObjectFacts f;
        f.exists = f.isTangible = f.isCreature = true;
        f.isDead = dead;
        f.invulnerable = invulnerable;
        return f;
    }

    void testTargets()
    {
        std::printf("-- SwgCuiTargets\n");
        World world;
        installWorld(world);
        UIPage *page = loadPage(kTargetsDoc, "targets");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiTargets *targets = new SwgCuiTargets(*page);
        targets->fetch();
        CHECK(targets->getButtonCollapse() && targets->getButtonExpand() && targets->getPageToggle());
        CHECK(targets->getStatusPanel() != nullptr && world.status != nullptr);
        if (!world.status)
            return;
        CHECK(world.status->full);                                            // setFullStatus(true)
        CHECK(world.status->getRefCount() >= 1);                              // fetch()
        CHECK(targets->getAction() != nullptr);
        CHECK(!targets->getAction()->performAction("anything", Unicode::String()));      // always false
        CHECK(world.actions.empty());                                         // the action is never registered
        CHECK(!targets->getIsSpace());
        // the workspace icon: "TargetsIcon", 32 x 32 at (64, 0), black at alpha 0x32
        CuiWorkspaceIcon *icon = targets->getWorkspaceIcon();
        CHECK(icon != nullptr);
        if (icon)
        {
            CHECK_EQ(icon->GetName(), std::string("TargetsIcon"));
            CHECK_EQ(static_cast<int>(icon->GetWidth()), 32);
            CHECK_EQ(static_cast<int>(icon->GetHeight()), 32);
            CHECK_EQ(static_cast<int>(icon->GetLocation().x), 64);
            CHECK_EQ(static_cast<int>(icon->GetLocation().y), 0);
            CHECK_EQ(static_cast<int>(icon->GetBackgroundColor().a), 0);        // the alpha is kept: the 0x32 of the constructor is dropped
            CHECK_EQ(static_cast<int>(icon->GetBackgroundColor().r) + icon->GetBackgroundColor().g + icon->GetBackgroundColor().b, 0);
            CHECK(targets->getIcon() == icon);
        }

        world.playerCreature = false;
        targets->update(0.1f);
        CHECK(world.status->log.size() == 1);                                 // only the full status call: nothing happened
        world.playerCreature = true;

        // no look-at target: the page hides, the toggle page follows the intended target / combat state
        world.lookAt = 0;
        world.engaged = false;
        targets->update(0.1f);
        CHECK(!page->IsVisible());
        CHECK(!targets->getPageToggle()->IsEnabled());
        world.engaged = true;
        targets->update(0.1f);
        CHECK(targets->getPageToggle()->IsEnabled());

        // a creature that is looked at: the status screen follows it and shows the bars
        world.lookAt = 5;
        world.facts[5] = creatureFacts();
        world.status->log.clear();
        targets->update(0.1f);
        CHECK(page->IsVisible());
        CHECK_EQ(world.status->target, static_cast<CombatHud::ObjectId>(5));
        CHECK_EQ(world.status->log.size(), static_cast<size_t>(3));
        CHECK_EQ(world.status->log[0], std::string("target:5"));
        CHECK_EQ(world.status->log[1], std::string("bars:111"));
        CHECK_EQ(world.status->log[2], std::string("update0"));
        world.status->log.clear();
        targets->update(0.1f);                                                // the same target: no second setTarget
        CHECK_EQ(world.status->log.size(), static_cast<size_t>(2));
        CHECK_EQ(world.status->log[0], std::string("bars:111"));

        // dead creatures, invulnerable objects and tangibles without hit points show no bars
        world.status->log.clear();
        world.facts[5] = creatureFacts(true, false);
        targets->update(0.1f);
        CHECK_EQ(world.status->log.size(), static_cast<size_t>(1));
        CHECK_EQ(world.status->log[0], std::string("bars:000"));
        world.status->log.clear();
        world.facts[5] = creatureFacts(false, true);
        targets->update(0.1f);
        CHECK_EQ(world.status->log[0], std::string("bars:000"));
        CombatHud::ObjectFacts crate;
        crate.exists = crate.isTangible = true;
        world.facts[6] = crate;
        world.lookAt = 6;
        world.status->log.clear();
        targets->update(0.1f);
        CHECK_EQ(world.status->log[0], std::string("target:6"));
        CHECK_EQ(world.status->log[1], std::string("bars:000"));              // a tangible without max hit points
        world.facts[6].hasMaxHitPoints = true;
        world.status->log.clear();
        targets->update(0.1f);
        CHECK_EQ(world.status->log[0], std::string("bars:111"));
        // something that is not tangible is not handed to the status screen
        CombatHud::ObjectFacts ghost;
        ghost.exists = true;
        world.facts[7] = ghost;
        world.lookAt = 7;
        world.status->log.clear();
        targets->update(0.1f);
        CHECK(world.status->target == 6);
        CHECK_EQ(world.status->log.back(), std::string("bars:000"));

        // collapse / expand
        world.log.clear();
        targets->OnButtonPressed(targets->getButtonCollapse());
        CHECK(world.log.size() == 1 && world.log[0] == "action:combatQueueCollapse");
        CHECK(!targets->getButtonCollapse()->IsVisible());
        CHECK(targets->getButtonExpand()->IsVisible());
        targets->OnButtonPressed(targets->getButtonExpand());
        CHECK(world.log.size() == 2 && world.log[1] == "action:combatQueueExpand");
        CHECK(targets->getButtonCollapse()->IsVisible());
        CHECK(!targets->getButtonExpand()->IsVisible());
        targets->OnButtonPressed(page);                                       // anything else is ignored
        CHECK_EQ(world.log.size(), static_cast<size_t>(2));

        // activation: the status screen activates, the mediator starts updating and updates once with a frame time of 0
        world.lookAt = 0;
        targets->activate(nullptr);
        CHECK(world.status->isActive());
        CHECK(targets->isUpdating());
        targets->deactivate();
        CHECK(!world.status->isActive());
        CHECK(!targets->isUpdating());
        targets->release();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
    }

    // ------------------------------------------------------------------------------------------------------------------------------- SwgCuiCombatQueue
    struct QueueHost : ClientCommandQueue::Host
    {
        bool hasPlayer() const override { return true; }
        bool hasPlayerCreature() const override { return true; }
        NetworkId getPlayerNetworkId() const override { return NetworkId(77); }
        NetworkId getPlayerIntendedTarget() const override { return NetworkId(0); }
        NetworkId findObjectByName(const Unicode::String &) const override { return NetworkId(0); }
        bool isTestIoWinMode() const override { return false; }
        void sendCommandToServer(uint32_t, uint32_t, const NetworkId &, const Unicode::String &) override {}
        void sendRemoveToServer(uint32_t seq) override { removes.push_back(seq); }
        void sendSystemMessage(const Unicode::String &) override {}
        Unicode::String localizeProse(const StringId &, const Unicode::String &, const Unicode::String &, const Unicode::String &) override { return Unicode::String(); }
        Unicode::String localizeProseTargetStringId(const StringId &, const StringId &) override { return Unicode::String(); }
        Unicode::String localize(const StringId &) override { return Unicode::String(); }
        bool tryLocalize(const StringId &, Unicode::String &) override { return false; }
        Unicode::String getLocomotionText(int) override { return Unicode::String(); }
        Unicode::String getStateText(int) override { return Unicode::String(); }
        std::vector<uint32_t> removes;
    };

    Command makeCommand(const char *name, uint32_t hash, bool toQueue)
    {
        Command c;
        c.m_commandName = name;
        c.m_commandHash = hash;
        c.m_defaultPriority = Command::CP_Default;
        c.m_visibleToClients = 1;
        c.m_targetType = 0;
        c.m_addToCombatQueue = toQueue;
        return c;
    }

    const char *const kQueueDoc =
        "<Page Name='top' Size='800,600'><Page Name='cq' Size='300,200'><Data Name='CodeData' stringAttack='Attack'/>"
        "<VolumePage Name='VolumePage' Size='300,150'/><Page Name='SampleItem' Size='300,20'><Image Name='Icon'/><Text Name='NameText'/></Page>"
        "<Button Name='ClearButton'/><Button Name='PeaceAttackButton'/><Text Name='TargetNameText'/></Page></Page>";

    int visibleItems(SwgCuiCombatQueue &q)
    {
        int n = 0;
        const UIBaseObject::UIObjectList &children = q.getVolumePage()->GetChildrenRef();
        for (UIBaseObject::UIObjectList::const_iterator it = children.begin(); it != children.end(); ++it)
            if (static_cast<UIWidget *>(*it)->IsVisible())
                ++n;
        return n;
    }

    void testCombatQueue()
    {
        std::printf("-- SwgCuiCombatQueue\n");
        World world;
        installWorld(world);
        QueueHost host;
        ClientCommandQueue::resetForTest();
        ClientCommandQueue::setHost(&host);
        ClientCommandQueue::install();
        const Command cmdA = makeCommand("Alpha", 0xA1, true);
        const Command cmdB = makeCommand("Beta", 0xB2, false);

        UIPage *page = loadPage(kQueueDoc, "cq");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiCombatQueue *queue = new SwgCuiCombatQueue(*page);
        queue->fetch();
        CHECK(queue->getVolumePage() && queue->getSampleItem() && queue->getButtonClear() && queue->getButtonPeace() && queue->getTargetNameText());
        CHECK_EQ(N(queue->getStringAttack()), std::string("Attack"));
        CHECK(!queue->getSampleItem()->IsVisible());
        CHECK(!page->IsEnabled());
        CHECK((queue->getTargetNameText()->GetFlags() & UIText::F_PreLocalized) != 0);
        CHECK(queue->getVisibleFlag());
        CHECK_EQ(world.actions.size(), static_cast<size_t>(3));
        CHECK(world.actions.count("combatQueueCollapse") && world.actions.count("combatQueueExpand") && world.actions.count("clearCombatQueue"));
        CHECK(!queue->isActive());

        // a command that goes to the combat queue activates the window and shows an item named after its sequence id
        world.engaged = true;
        const uint32_t seqA = ClientCommandQueue::enqueueCommand(cmdA, NetworkId(0), U(""));
        CHECK(seqA != 0);
        CHECK(queue->isActive());
        CHECK_EQ(visibleItems(*queue), 1);
        {
            UIPage *item = queue->findItem(seqA);
            CHECK(item != nullptr);
            if (item)
            {
                CHECK_EQ(item->GetName(), std::to_string(seqA));
                CHECK(near(item->GetOpacity(), 1.0f));
                UIText *name = dynamic_cast<UIText *>(item->GetObjectFromPath("NameText", TUIText));
                CHECK(name && N(name->GetText()) == "Alpha");                // no string table: the raw command name
                CHECK(item->IsEnabled());
            }
        }
        bool iconSet = false;
        for (size_t i = 0; i < world.log.size(); ++i)
            iconSet = iconSet || world.log[i] == "icon:/Alpha";
        CHECK(iconSet);
        // a command that is not flagged does not show
        ClientCommandQueue::enqueueCommand(cmdB, NetworkId(0), U(""));
        CHECK_EQ(visibleItems(*queue), 1);
        // a second flagged command while active: a new item (opacity 0, it fades in)
        const uint32_t seqA2 = ClientCommandQueue::enqueueCommand(cmdA, NetworkId(0), U(""));
        CHECK_EQ(visibleItems(*queue), 2);
        CHECK_EQ(queue->getItemCount(), 2);
        if (UIPage *item = queue->findItem(seqA2))
            CHECK(near(item->GetOpacity(), 0.0f));
        else
            CHECK(false);

        // the server removes the first command: its item starts a cooldown of the announced wait time
        ClientCommandQueue::handleCommandRemoved(seqA, 2.0f);
        CHECK_EQ(queue->getCooldowns().size(), static_cast<size_t>(1));
        CHECK(near(queue->getCooldowns().begin()->second.total, 2.0f));
        queue->update(0.5f);
        CHECK(near(queue->getCooldowns().begin()->second.remaining, 1.5f));
        // the entry left the client queue, so the item (still shown) fades: opacity = remaining / total, yellow
        if (UIPage *item = queue->findItem(seqA))
        {
            CHECK(near(item->GetOpacity(), 0.75f));
            CHECK_EQ(item->GetColor().r, UIColor::yellow.r);
            CHECK_EQ(item->GetColor().b, UIColor::yellow.b);
        }
        else
            CHECK(false);
        queue->update(1.6f);                                                  // remaining < 0: the item is hidden, the cooldown ends
        CHECK(queue->getCooldowns().empty());
        CHECK_EQ(visibleItems(*queue), 1);
        CHECK_EQ(queue->getItemCount(), 1);

        // clear: every flagged command still in the queue is removed
        host.removes.clear();
        queue->OnButtonPressed(queue->getButtonClear());
        CHECK_EQ(host.removes.size(), static_cast<size_t>(1));
        CHECK(host.removes.size() == 1 && host.removes[0] == seqA2);
        world.log.clear();
        queue->OnButtonPressed(queue->getButtonPeace());
        CHECK(world.log.size() == 1 && world.log[0] == "peace");

        // the actions: collapse hides the window, expand shows it again; the clear action empties the queue
        CHECK(world.actions["combatQueueCollapse"]->performAction("combatQueueCollapse", Unicode::String()));
        CHECK(!queue->getVisibleFlag());
        CHECK(!queue->isActive());
        CHECK(world.actions["combatQueueExpand"]->performAction("combatQueueExpand", Unicode::String()));
        CHECK(queue->isActive());
        CHECK(!world.actions["clearCombatQueue"]->performAction("nothing", Unicode::String()));
        host.removes.clear();
        const uint32_t seqA3 = ClientCommandQueue::enqueueCommand(cmdA, NetworkId(0), U(""));
        CHECK(world.actions["clearCombatQueue"]->performAction("clearCombatQueue", Unicode::String()));
        CHECK(host.removes.size() == 1 && host.removes[0] == seqA3);
        CHECK_EQ(host.removes.size(), static_cast<size_t>(1));

        // leaving combat hides the window; the player's state changes re-evaluate it
        world.engaged = false;
        int dummy = 0;
        world.isPlayerHandle = &dummy;
        queue->onStatesChanged(*reinterpret_cast<const CreatureObject *>(&dummy));
        CHECK(!queue->isActive());
        world.engaged = true;
        int other = 0;
        queue->onStatesChanged(*reinterpret_cast<const CreatureObject *>(&other));      // another creature: ignored
        CHECK(!queue->isActive());
        queue->onStatesChanged(*reinterpret_cast<const CreatureObject *>(&dummy));
        CHECK(queue->isActive());

        // the target name: cut from the last '/' on
        world.defender = 7;
        world.names[7] = "Stormtrooper/Elite";
        queue->updateTargetName();
        CHECK_EQ(N(queue->getTargetNameText()->GetLocalText()), std::string("/Elite"));
        CHECK_EQ(queue->getLastTarget(), static_cast<CombatHud::ObjectId>(7));
        world.defender = 8;
        world.names[8] = "Plain";
        queue->updateTargetName();
        CHECK_EQ(N(queue->getTargetNameText()->GetLocalText()), std::string("Plain"));
        world.defender = 0;
        queue->updateTargetName();
        CHECK(queue->getTargetNameText()->GetLocalText().empty());
        world.player = false;
        world.defender = 7;
        queue->updateTargetName();                                            // no player: nothing changes
        CHECK(queue->getTargetNameText()->GetLocalText().empty());
        world.player = true;

        // the context menu of the item list
        UIMessage context;
        context.Type = UIMessage::ContextRequest;
        context.MouseCoords = UIPoint(10, 12);
        CHECK(queue->OnMessage(page, context));                               // not the list: passes on
        UIMessage move;
        move.Type = UIMessage::MouseMove;
        CHECK(queue->OnMessage(queue->getVolumePage(), move));
        UIMenuContext::PopContextWidgets(nullptr);
        CHECK(!queue->OnMessage(queue->getVolumePage(), context));             // consumed: a one item popup menu is on the context stack
        UIPage *contextPage = UIMenuContext::GetContextPage();
        CHECK(contextPage != nullptr && !contextPage->GetChildrenRef().empty());
        if (contextPage && !contextPage->GetChildrenRef().empty())
        {
            UIPopupMenu *popup = dynamic_cast<UIPopupMenu *>(contextPage->GetChildrenRef().front());
            CHECK(popup != nullptr);
        }
        UIMenuContext::PopContextWidgets(nullptr);

        // deactivation drops the cooldowns and the callbacks; destruction removes the actions
        queue->deactivate();
        CHECK(queue->getCooldowns().empty());
        queue->release();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
        CHECK(world.actions.empty());
        ClientCommandQueue::resetForTest();
    }

    // ------------------------------------------------------------------------------------------------------------------------------- AllTargets
    // The expectations below are worked out by hand from the behaviour of the original.
    bool nearf(float a, float b, float eps = 1e-5f) { return std::fabs(a - b) < eps; }

    void testAllTargetsMath()
    {
        std::printf("-- AllTargetsMath\n");
        // the dominant amount picks the base colour, the others add their share of it
        UIColor c = AllTargetsMath::damageColor(10, 0, 0);
        CHECK(c.r == 255 && c.g == 0 && c.b == 0 && c.a == 255);
        c = AllTargetsMath::damageColor(0, 10, 0);
        CHECK(c.r == 0 && c.g == 255 && c.b == 0 && c.a == 255);
        c = AllTargetsMath::damageColor(0, 0, 10);
        CHECK(c.r == 0 && c.g == 0 && c.b == 255 && c.a == 255);
        c = AllTargetsMath::damageColor(10, 5, 0);                              // red, green 5/10 -> 127.5 -> 127
        CHECK(c.r == 255 && c.g == 127 && c.b == 0);
        c = AllTargetsMath::damageColor(4, 8, 8);                               // action is not smaller than mind: green wins the tie with mind; red 4/8, blue 8/8
        CHECK(c.r == 127 && c.g == 255 && c.b == 255);
        c = AllTargetsMath::damageColor(30, 10, 0);                             // 10/30 as a float is 0.33333334 -> 85.0000025 -> 85
        CHECK(c.r == 255 && c.g == 85 && c.b == 0);
        c = AllTargetsMath::damageColor(0, 0, 0);                               // all equal: red, nothing added
        CHECK(c.r == 255 && c.g == 0 && c.b == 0 && c.a == 255);

        // size / opacity falloff.  range 160 (half 80): d = 10 -> x = 1 - 100 / 160
        AllTargetsMath::StatusLayout l = AllTargetsMath::statusLayout(100.0f, 160.0f, 60, 20, 80, 40);
        CHECK(nearf(l.opacity, 1.0f));
        CHECK_EQ(l.width, 90);                                                  // 60 + trunc(0.375 * 80)
        CHECK_EQ(l.height, 35);                                                 // 20 + trunc(0.375 * 40)
        l = AllTargetsMath::statusLayout(14400.0f, 160.0f, 60, 20, 80, 40);     // d = 120: fading, x clamped to 0
        CHECK(nearf(l.opacity, 0.5f));
        CHECK_EQ(l.width, 60);
        CHECK_EQ(l.height, 20);
        l = AllTargetsMath::statusLayout(6400.0f, 160.0f, 60, 20, 80, 40);      // d = 80 exactly half: not fading
        CHECK(nearf(l.opacity, 1.0f));

        // outside when a plane has the point strictly on its positive side
        std::vector<CombatHud::ClipPlane> planes;
        CombatHud::ClipPlane p0 = { 0.0f, 0.0f, 1.0f, -100.0f };
        CombatHud::ClipPlane p1 = { 1.0f, 0.0f, 0.0f, -50.0f };
        planes.push_back(p0);
        planes.push_back(p1);
        const float inside[3] = { 0.0f, 0.0f, 20.0f };
        const float onPlane[3] = { 50.0f, 0.0f, 100.0f };                       // exactly 0 on both planes: inside
        const float outsideZ[3] = { 0.0f, 0.0f, 100.5f };
        const float outsideX[3] = { 51.0f, 0.0f, 0.0f };
        CHECK(AllTargetsMath::pointInsideClipPlanes(planes, inside));
        CHECK(AllTargetsMath::pointInsideClipPlanes(planes, onPlane));
        CHECK(!AllTargetsMath::pointInsideClipPlanes(planes, outsideZ));
        CHECK(!AllTargetsMath::pointInsideClipPlanes(planes, outsideX));
        CHECK(AllTargetsMath::pointInsideClipPlanes(std::vector<CombatHud::ClipPlane>(), outsideZ));      // no planes: inside

        // arrow rotation in turns: ground = yaw of the target minus the camera yaw
        CombatHud::CameraFrame frame;
        const float left[3] = { 10.0f, 0.0f, 0.0f };
        const float behind[3] = { 0.0f, 0.0f, -10.0f };
        CHECK(nearf(AllTargetsMath::arrowRotation(false, frame, left), 0.25f));
        CHECK(nearf(AllTargetsMath::arrowRotation(false, frame, behind), 0.5f));
        frame.matrix[0][2] = 1.0f; frame.matrix[2][2] = 0.0f;                   // the camera looks along +x: forward yaw = pi / 2
        frame.matrix[0][0] = 0.0f; frame.matrix[2][0] = -1.0f;
        CHECK(nearf(AllTargetsMath::arrowRotation(false, frame, left), 0.0f));
        // space: the direction in camera space, normalised, atan2(x, y)
        CombatHud::CameraFrame identity;
        const float up[3] = { 0.0f, 3.0f, 0.0f };
        const float right[3] = { 2.0f, 0.0f, 0.0f };
        CHECK(nearf(AllTargetsMath::arrowRotation(true, identity, up), 0.0f));
        CHECK(nearf(AllTargetsMath::arrowRotation(true, identity, right), 0.25f));
        float tiny[3] = { 1e-7f, 0.0f, 0.0f };
        CHECK(!AllTargetsMath::normalize(tiny));                                // below the 1e-05 floor: untouched
        CHECK(tiny[0] == 1e-7f);
    }

    // the scripted world of the target brackets
    struct TargetsWorld
    {
        TargetsWorld() : range(160.0f), showWaypoints(true), accuracyOk(true), accuracy(0.739f) {}      // the accuracy is a chance in 0 .. 1
        CombatHud::CameraFrame camera;
        float range;
        std::vector<CombatHud::ObjectId> scan;
        std::map<int64_t, CombatHud::TargetCandidate> candidates;
        std::set<int64_t> seen;
        std::map<int64_t, std::pair<int, int> > screen;
        std::map<int64_t, int> textHeights;
        std::vector<std::string> log;
        std::map<int64_t, bool> sphereInView;
        std::map<int64_t, std::vector<float> > sphere;
        std::vector<CombatHud::ClipPlane> planes;
        std::vector<CombatHud::WaypointInfo> waypoints;
        bool showWaypoints;
        bool accuracyOk;
        float accuracy;
        std::vector<FakeStatus *> reticles;
        float lastAccuracyDistance = -1.0f;
    };
    TargetsWorld *&targetsPtr() { static TargetsWorld *t = nullptr; return t; }

    void installTargetsWorld(TargetsWorld &t)
    {
        targetsPtr() = &t;
        CombatHud::Services &s = CombatHud::services();
        s.getTargetingCamera = [](CombatHud::CameraFrame &f) { f = targetsPtr()->camera; f.valid = true; return true; };
        s.getTargetingRange = [] { return targetsPtr()->range; };
        s.getTargetScreenCenter = [](int &x, int &y) { x = 400; y = 300; };
        s.findObjectsInSphere = [](const float *, float, std::vector<CombatHud::ObjectId> &out) { out = targetsPtr()->scan; };
        s.getTargetCandidate = [](CombatHud::ObjectId id) {
            std::map<int64_t, CombatHud::TargetCandidate>::const_iterator it = targetsPtr()->candidates.find(id);
            return it == targetsPtr()->candidates.end() ? CombatHud::TargetCandidate() : it->second;
        };
        s.isTargetSeenFromCamera = [](CombatHud::ObjectId id) { return targetsPtr()->seen.count(id) != 0; };
        s.projectTargetToScreen = [](CombatHud::ObjectId id, int &x, int &y) {
            std::map<int64_t, std::pair<int, int> >::const_iterator it = targetsPtr()->screen.find(id);
            if (it == targetsPtr()->screen.end())
                return false;
            x = it->second.first;
            y = it->second.second;
            return true;
        };
        s.getTargetTextHeight = [](CombatHud::ObjectId id) { return targetsPtr()->textHeights[id]; };
        s.setTargetTextHeight = [](CombatHud::ObjectId id, int h) { targetsPtr()->textHeights[id] = h; targetsPtr()->log.push_back("textHeight:" + std::to_string(id) + "=" + std::to_string(h)); };
        s.getTargetAccuracy = [](CombatHud::ObjectId id, float distance, float &acc) {
            targetsPtr()->log.push_back("accuracy:" + std::to_string(id));
            targetsPtr()->lastAccuracyDistance = distance;
            acc = targetsPtr()->accuracy;
            return id == 100 ? targetsPtr()->accuracyOk : false;
        };
        s.isSphereInView = [](const float *c, float) {
            for (std::map<int64_t, std::vector<float> >::const_iterator it = targetsPtr()->sphere.begin(); it != targetsPtr()->sphere.end(); ++it)
                if (it->second[0] == c[0] && it->second[1] == c[1] && it->second[2] == c[2])
                    return targetsPtr()->sphereInView[it->first];
            return false;
        };
        s.getTargetSphere = [](CombatHud::ObjectId id, float *c, float &r) {
            std::map<int64_t, std::vector<float> >::const_iterator it = targetsPtr()->sphere.find(id);
            if (it == targetsPtr()->sphere.end())
                return false;
            c[0] = it->second[0]; c[1] = it->second[1]; c[2] = it->second[2];
            r = it->second[3];
            return true;
        };
        s.getCameraClipPlanes = [](std::vector<CombatHud::ClipPlane> &out) { out = targetsPtr()->planes; };
        s.getPlayerCreatureId = [] { return static_cast<CombatHud::ObjectId>(1); };
        s.getPlayerPosition = [](float *p) { p[0] = 0.0f; p[1] = 0.0f; p[2] = 0.0f; };
        s.getShowWaypointArrows = [] { return targetsPtr()->showWaypoints; };
        s.getWaypoints = [](std::vector<CombatHud::WaypointInfo> &out) { out = targetsPtr()->waypoints; };
        s.createReticle = [](UIPage &page) -> CuiMediator * {
            FakeStatus *r = new FakeStatus(page);
            targetsPtr()->reticles.push_back(r);
            return r;
        };
    }

    const char *const kAllTargetsDoc =
        "<Page Name='top' Size='800,600'><Page Name='targets' Size='800,600'><Data Name='CodeData'/>"
        "<Page Name='sampleStatus' Size='100,40'><Page Name='accuracy' Size='30,10'><Text Name='text'/></Page></Page>"
        "<Page Name='sampleReticle' Size='32,32'/><Page Name='sampleArrow' Size='16,16'/><Page Name='sampleWaypointArrow' Size='12,12'/>"
        "<Text Name='textDamageSample' Size='40,12'/></Page></Page>";

    CombatHud::TargetCandidate candidate(int64_t id, float z, int64_t primaryDefender, bool creature = true)
    {
        CombatHud::TargetCandidate c;
        c.id = id;
        c.facts.exists = c.facts.isTangible = true;
        c.facts.isCreature = creature;
        c.facts.hasMaxHitPoints = !creature;
        c.inVisibleCell = true;
        c.attackable = true;
        c.primaryDefender = primaryDefender;
        c.position[2] = z;
        return c;
    }

    UIText *statusAccuracyText(FakeStatus *status)
    {
        UIBaseObject *acc = status->getPage().GetChild("accuracy");
        UIBaseObject *text = acc ? acc->GetChild("text") : nullptr;
        return dynamic_cast<UIText *>(text);
    }

    void testAllTargets()
    {
        std::printf("-- SwgCuiAllTargets / SwgCuiAllTargetsGround\n");
        World world;
        installWorld(world);
        TargetsWorld tw;
        installTargetsWorld(tw);
        world.playerCreature = true;

        UIPage *page = loadPage(kAllTargetsDoc, "targets");
        CHECK(page != nullptr);
        if (!page)
            return;
        UIPage *sampleStatus = dynamic_cast<UIPage *>(page->GetChild("sampleStatus"));
        sampleStatus->SetMinimumSize(UISize(60, 20));
        sampleStatus->SetMaximumSize(UISize(140, 60));
        dynamic_cast<UIText *>(page->GetChild("textDamageSample"))->SetMinimumSize(UISize(40, 12));       // the constructor sizes the sample to its minimum size

        SwgCuiAllTargetsGround *targets = new SwgCuiAllTargetsGround(*page);
        targets->fetch();
        CHECK(!targets->getIsSpace());
        CHECK_EQ(targets->getStatusMinWidth(), 60);
        CHECK_EQ(targets->getStatusMinHeight(), 20);
        CHECK_EQ(targets->getStatusSpanWidth(), 80);                            // maximum minus minimum
        CHECK_EQ(targets->getStatusSpanHeight(), 40);

        // construction: the renderer page, the two reticle clones, the two arrows
        CHECK(targets->getRenderer() != nullptr);
        if (targets->getRenderer())
        {
            CHECK_EQ(targets->getRenderer()->GetName(), std::string("SwgCuiAllTargetsMyRenderer"));
            CHECK_EQ(static_cast<int>(targets->getRenderer()->GetWidth()), 800);
            CHECK(targets->getRenderer()->GetParent() == page);
            CHECK(targets->getRenderer()->Clone() == nullptr);
        }
        UIPage *lookAtPage = dynamic_cast<UIPage *>(page->GetChild("lookAt"));
        UIPage *combatPage = dynamic_cast<UIPage *>(page->GetChild("combat"));
        CHECK(lookAtPage != nullptr && combatPage != nullptr);
        CHECK(lookAtPage && lookAtPage->GetColor() == UIColor(0, 255, 0, 255));
        CHECK(combatPage && combatPage->GetColor() == UIColor(255, 0, 0, 255));
        CHECK_EQ(tw.reticles.size(), static_cast<size_t>(2));
        CHECK(targets->getReticleLookAt() == tw.reticles[0] && targets->getReticleCombat() == tw.reticles[1]);
        CHECK(targets->getCurrentReticle() == targets->getReticleLookAt());
        UIPage *arrowTarget = targets->getArrowTarget();
        UIPage *arrowCombat = targets->getArrowCombat();
        CHECK(arrowTarget != nullptr && arrowCombat != nullptr);
        if (arrowTarget && arrowCombat)
        {
            CHECK_EQ(arrowTarget->GetName(), std::string("arrowTarget"));
            CHECK_EQ(arrowCombat->GetName(), std::string("arrowCombat"));
            CHECK(arrowTarget->GetColor() == UIColor(0, 0x44, 0xff, 0xff));
            CHECK(arrowCombat->GetColor() == UIColor(0xff, 0xaa, 0, 0xff));
            CHECK_EQ(static_cast<int>(arrowTarget->GetWidth()), 16);            // square, side = its height
            CHECK_EQ(static_cast<int>(arrowCombat->GetWidth()), 24);            // 16 * 3 / 2
            CHECK_EQ(static_cast<int>(arrowCombat->GetHeight()), 24);
            CHECK(arrowTarget->IsVisible() && !arrowTarget->IsEnabled());
            CHECK(arrowCombat->IsVisible() && !arrowCombat->IsEnabled());
        }
        UIPage *sampleWaypoint = dynamic_cast<UIPage *>(page->GetChild("sampleWaypointArrow"));
        CHECK(sampleWaypoint && sampleWaypoint->GetMaximumSize().x == 32 && sampleWaypoint->GetMaximumSize().y == 32);   // the combat arrow plus 8
        CHECK(sampleWaypoint && sampleWaypoint->GetWidth() == 32 && !sampleWaypoint->IsVisible());
        CHECK(!sampleStatus->IsVisible());
        UIText *damageSample = dynamic_cast<UIText *>(page->GetChild("textDamageSample"));
        CHECK(damageSample && !damageSample->IsVisible() && (damageSample->GetFlags() & UIText::F_PreLocalized));
        {   // the damage number effectors exist (UIOpacityEffector + UISizeEffector), so nothing reports them any more
            bool damageEffectorsReported = false;
            const std::set<std::string> &reports = CombatHud::unimplementedReports();
            for (std::set<std::string>::const_iterator r = reports.begin(); r != reports.end(); ++r)
                if (r->find("damage number effectors") != std::string::npos)
                    damageEffectorsReported = true;
            CHECK(!damageEffectorsReported);
        }

        // ---- one frame -----------------------------------------------------------------------------------------------------------------------------
        const int64_t kLook = 100, kDefend = 200, kAttacker = 300;
        world.lookAt = kLook;
        world.defender = kDefend;
        world.facts[kLook] = creatureFacts();
        world.facts[kDefend] = creatureFacts();
        tw.candidates[1] = candidate(1, 0, 0);                                  // the player: skipped
        tw.candidates[kLook] = candidate(kLook, 10, 0);                         // d^2 = 100
        tw.candidates[kDefend] = candidate(kDefend, 120, 0);                    // d^2 = 14400: beyond half the range
        tw.candidates[kAttacker] = candidate(kAttacker, 50, 1);                 // attacks the player: d^2 = 2500
        tw.candidates[400] = candidate(400, 20, 0);                             // not attacking the player: skipped
        tw.candidates[500] = candidate(500, 20, 1);                             // dead
        tw.candidates[500].facts.isDead = true;
        tw.candidates[600] = candidate(600, 20, 1);                             // invulnerable
        tw.candidates[600].facts.invulnerable = true;
        tw.candidates[700] = candidate(700, 20, 1);                             // attacking but not seen from the camera
        tw.candidates[800] = candidate(800, 20, 1, false);                      // a tangible with hit points: shown
        tw.candidates[850] = candidate(850, 20, 1, false);                      // a tangible without hit points: skipped
        tw.candidates[850].facts.hasMaxHitPoints = false;
        tw.candidates[900] = candidate(900, 20, 1);                             // not in a visible cell
        tw.candidates[900].inVisibleCell = false;
        tw.candidates[kLook].position[2] = 10;
        const int64_t scanIds[] = { 900, 850, 800, 700, 600, 500, 400, kAttacker, 1 };
        tw.scan.assign(scanIds, scanIds + 9);
        const int64_t seenIds[] = { 800, kAttacker, 400, 500, 600, 900, 850 };
        for (size_t i = 0; i < 7; ++i)
            tw.seen.insert(seenIds[i]);
        tw.screen[kLook] = std::make_pair(400, 200);
        tw.screen[kDefend] = std::make_pair(500, 250);
        tw.screen[kAttacker] = std::make_pair(300, 260);
        tw.screen[800] = std::make_pair(100, 100);
        tw.textHeights[kLook] = 5;
        tw.sphere[kLook] = std::vector<float>({ 10.0f, 0.0f, 0.0f, 1.0f });      // to the camera's left
        tw.sphere[kDefend] = std::vector<float>({ 0.0f, 0.0f, -10.0f, 1.0f });
        tw.sphereInView[kLook] = false;
        tw.sphereInView[kDefend] = true;
        tw.showWaypoints = false;

        targets->update(0.25f);
        CHECK(nearf(targets->getDeltaTime(), 0.25f));
        targets->updateTargets();

        CHECK(page->GetLocation().x == 0 && page->GetLocation().y == 0);        // centred at (400, 300): 800 x 600 page -> (0, 0)
        const SwgCuiAllTargets::StatusMap &map = targets->getStatusMap();
        CHECK_EQ(map.size(), static_cast<size_t>(4));                           // look-at, defender, the attacker and the tangible with hit points
        CHECK(map.count(kLook) && map.count(kDefend) && map.count(kAttacker) && map.count(800));
        CHECK(!map.count(400) && !map.count(500) && !map.count(600) && !map.count(700) && !map.count(850) && !map.count(900) && !map.count(1));
        CHECK_EQ(world.statuses.size(), static_cast<size_t>(4));
        FakeStatus *sLook = nullptr, *sDefend = nullptr, *sAttacker = nullptr, *s800 = nullptr;
        for (size_t i = 0; i < world.statuses.size(); ++i)
        {
            if (world.statuses[i]->target == kLook) sLook = world.statuses[i];
            if (world.statuses[i]->target == kDefend) sDefend = world.statuses[i];
            if (world.statuses[i]->target == kAttacker) sAttacker = world.statuses[i];
            if (world.statuses[i]->target == 800) s800 = world.statuses[i];
        }
        CHECK(sLook && sDefend && sAttacker);
        if (!sLook || !sDefend || !sAttacker)
            return;
        // d = 10: 60 + trunc(0.375 * 80) x 20 + trunc(0.375 * 40); centred above the screen point plus the text height
        CHECK_EQ(static_cast<int>(sLook->getPage().GetWidth()), 90);
        CHECK_EQ(static_cast<int>(sLook->getPage().GetHeight()), 35);
        CHECK_EQ(sLook->getPage().GetLocation().x, 400 - 45);
        CHECK_EQ(sLook->getPage().GetLocation().y, 200 - 35 + 5);
        CHECK(nearf(sLook->getPage().GetOpacity(), 1.0f));
        CHECK_EQ(tw.textHeights[kLook], 5 - 35);
        // d = 120 > half the range: faded to 0.5, and the minimum size
        CHECK(nearf(sDefend->getPage().GetOpacity(), 0.5f));
        CHECK_EQ(static_cast<int>(sDefend->getPage().GetWidth()), 60);
        CHECK_EQ(static_cast<int>(sDefend->getPage().GetHeight()), 20);
        CHECK_EQ(sDefend->getPage().GetLocation().x, 500 - 30);
        CHECK(sLook->getPage().IsVisible() && sDefend->getPage().IsVisible() && sAttacker->getPage().IsVisible());
        CHECK(sLook->hasState(CuiMediator::MS_active));
        // the windows are re-added nearest first: the last children of the page, in order of squared distance (100, 400 of 800, 2500, 14400)
        {
            const auto &children = page->GetChildrenRef();
            std::vector<UIBaseObject *> all(children.begin(), children.end());
            std::vector<UIBaseObject *> tail(all.end() - 5, all.end() - 1);        // the renderer was moved to the end of the list (MoveChild 3)
            CHECK(all.back() == targets->getRenderer());
            CHECK(tail[0] == &sLook->getPage());
            CHECK(s800 && tail[1] == &s800->getPage());
            CHECK(tail[2] == &sAttacker->getPage());
            CHECK(tail[3] == &sDefend->getPage());
        }
        // the accuracy readout: only on the look-at / combat target
        UIText *accLook = statusAccuracyText(sLook);
        UIText *accDefend = statusAccuracyText(sDefend);
        UIText *accAttacker = statusAccuracyText(sAttacker);
        CHECK(accLook && accDefend && accAttacker);
        if (accLook && accDefend && accAttacker)
        {
            CHECK(sLook->getPage().GetChild("accuracy") && dynamic_cast<UIWidget *>(sLook->getPage().GetChild("accuracy"))->IsVisible());
            // __ftol((0.739f - 0.5f) * 100.0f) = trunc(23.9) = 23; "%+d%" prints the sign and the number (the lone '%' prints nothing)
            CHECK_EQ(N(accLook->GetLocalText()), std::string("+23"));
            CHECK_EQ(N(accDefend->GetLocalText()), std::string("\\#ff0000---")); // no estimate
            CHECK(!dynamic_cast<UIWidget *>(sAttacker->getPage().GetChild("accuracy"))->IsVisible());
        }
        CHECK(nearf(tw.lastAccuracyDistance, 120.0f));                          // the last estimate asked is the defender's: player-to-target distance minus the radius (0)
        // the arrows: the look-at target is off screen to the camera's left (a quarter turn), the defender is in view
        CHECK(arrowTarget->IsEnabled());
        CHECK(nearf(arrowTarget->GetRotation(), 0.25f));
        CHECK(!arrowCombat->IsEnabled());
        CHECK(nearf(arrowCombat->GetRotation(), 0.5f));                         // opacity > 0: the rotation is still maintained

        // ---- the next frame: the attacker and the tangible are gone -------------------------------------------------------------------------------
        tw.scan.clear();
        tw.candidates.erase(kAttacker);
        tw.candidates.erase(800);
        tw.accuracy = 0.35f;                                                    // the base chance: below even, so the readout is negative
        targets->updateTargets();
        if (accLook)
            CHECK_EQ(N(accLook->GetLocalText()), std::string("-15"));           // trunc((0.35f - 0.5f) * 100.0f) = trunc(-15.000001) = -15 (toward zero)
        CHECK_EQ(map.size(), static_cast<size_t>(2));
        CHECK(map.count(kLook) && map.count(kDefend));
        CHECK_EQ(targets->getStatusPool().size(), static_cast<size_t>(2));       // moved to the pool: not active any more
        CHECK(!sAttacker->hasState(CuiMediator::MS_active));

        // a new attacker re-uses a pooled window instead of creating a third: the pool entry's page still has its parent
        tw.candidates[1000] = candidate(1000, 30, 1);
        tw.seen.insert(1000);
        tw.screen[1000] = std::make_pair(10, 20);
        tw.scan.push_back(1000);
        const size_t created = world.statuses.size();
        targets->updateTargets();
        CHECK_EQ(world.statuses.size(), created);
        CHECK(map.count(1000) == 1);
        CHECK_EQ(targets->getStatusPool().size(), static_cast<size_t>(1));
        CHECK(s800->target == 1000);                                            // the pool is popped from the back: the window of 800

        // ---- waypoint arrows ----------------------------------------------------------------------------------------------------------------------
        tw.showWaypoints = true;
        CombatHud::ClipPlane far = { 0.0f, 0.0f, 1.0f, -100.0f };
        tw.planes.push_back(far);
        CombatHud::WaypointInfo w1, w2, w3, w4, w5;
        w1.present = w1.hasPlanetRecord = w1.planetIsWorld = true; w1.position[2] = 20.0f; w1.colorArgb[0] = 1.0f; w1.colorArgb[1] = 1.0f; w1.colorArgb[2] = 0.5f; w1.colorArgb[3] = 0.0f;
        w2 = w1; w2.position[2] = 500.0f;                                       // beyond the plane: out of view
        w3 = w1; w3.hasPlanetRecord = false;                                    // no planet record: hidden
        w4 = w1; w4.planetIsWorld = false;                                      // another planet: not in view
        w5.present = false;                                                     // an empty entry: skipped
        tw.waypoints.push_back(w1); tw.waypoints.push_back(w2); tw.waypoints.push_back(w3); tw.waypoints.push_back(w4); tw.waypoints.push_back(w5);
        targets->updateTargets();
        std::vector<UIPage *> &arrows = targets->getRenderer()->getWaypointArrows();
        CHECK_EQ(arrows.size(), static_cast<size_t>(5));
        if (arrows.size() == 5)
        {
            CHECK(arrows[0] && arrows[1] && arrows[2] && arrows[3] && !arrows[4]);
            CHECK_EQ(arrows[0]->GetName(), std::string("waypoint"));
            CHECK(arrows[0]->GetParent() == targets->getRenderer());
            CHECK(arrows[0]->IsVisible() && !arrows[0]->IsEnabled());           // in view
            CHECK(arrows[0]->GetColor() == UIColor(255, 127, 0, 255));          // VectorArgb (a=1, r=1, g=0.5, b=0)
            CHECK(arrows[1]->IsVisible() && arrows[1]->IsEnabled());            // out of view: the arrow shows
            CHECK(!arrows[2]->IsVisible());
            CHECK(arrows[3]->IsVisible() && arrows[3]->IsEnabled());
            CHECK(nearf(arrows[1]->GetRotation(), 0.0f));                       // straight ahead: yaw of the direction equals the camera yaw
        }
        tw.waypoints.resize(1);                                                 // fewer entries: the extra arrows are removed
        targets->updateTargets();
        CHECK_EQ(targets->getRenderer()->getWaypointArrows().size(), static_cast<size_t>(1));
        tw.showWaypoints = false;                                               // the preference off: all gone
        targets->updateTargets();
        CHECK(targets->getRenderer()->getWaypointArrows().empty());

        // ---- damage numbers --------------------------------------------------------------------------------------------------------------------
        targets->addDamageText(UIPoint(100, 50), false, 30, 10, 0);
        CHECK_EQ(targets->getDamageTexts().size(), static_cast<size_t>(1));
        if (targets->getDamageTexts().size() == 1)
        {
            UIText *t = targets->getDamageTexts()[0];
            CHECK_EQ(N(t->GetLocalText()), std::string("40"));
            CHECK(t->GetTextColor() == UIColor(255, 85, 0, 255));
            CHECK(t->IsVisible());
            CHECK_EQ(t->GetLocation().x, 100 - 40);                             // right aligned to the point
            CHECK_EQ(t->GetLocation().y, 50);
            CHECK(t->GetParent() == page);
            t->SetOpacity(0.0f);                                                // faded out: removed by the next frame
            targets->updateTargets();
            CHECK(targets->getDamageTexts().empty());
        }
        targets->addDamageText(UIPoint(-30, -5), true, 0, 0, 7);                // clamped to the page's top left
        CHECK_EQ(targets->getDamageTexts().size(), static_cast<size_t>(1));
        if (targets->getDamageTexts().size() == 1)
        {
            CHECK_EQ(targets->getDamageTexts()[0]->GetLocation().x, 0);
            CHECK_EQ(targets->getDamageTexts()[0]->GetLocation().y, 0);
            CHECK(targets->getDamageTexts()[0]->GetTextColor() == UIColor(0, 0, 255, 255));
        }

        // ---- no player creature: the frame only repositions --------------------------------------------------------------------------------------
        world.playerCreature = false;
        const size_t before = world.statuses.size();
        targets->updateTargets();
        CHECK_EQ(world.statuses.size(), before);

        // ---- activation: updating on/off, deactivation drops the windows and the reticles -------------------------------------------------------
        world.playerCreature = true;
        targets->activate();
        targets->deactivate();
        CHECK(!sLook->hasState(CuiMediator::MS_active));
        targets->release();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
    }

    // ------------------------------------------------------------------------------------------------------------------------------- registration
    void testRegistration()
    {
        std::printf("-- factory registration\n");
        CuiMediatorFactory::install();
        CombatHudSetup::registerMediators();
        CuiMediatorFactory::ConstructorBase *c = CuiMediatorFactory::findConstructor("WS_NetStatus");
        CHECK(c != nullptr);
        if (c)
        {
            CHECK(c->isDuplicateOnly());
            CHECK(c->getTypeId() == typeid(SwgCuiNetStatus));
        }
        CombatHudSetup::registerMediators();                                  // a second call leaves the registration alone
        CuiMediatorFactory::remove();
    }
}

int main()
{
    testNetStats();
    testNetStatus();
    testIncap();
    testSystemMessage();
    testTargets();
    testCombatQueue();
    testAllTargetsMath();
    testAllTargets();
    testRegistration();
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
