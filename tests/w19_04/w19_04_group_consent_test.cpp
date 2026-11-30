// w19_04_group_consent_test -- the group invitation window, end to end.
//
// Core3 invites a player by setting the creature's group inviter variable (CreatureObjectDeltaMessage6::updateInviterId: CREO package 6, update 0x07, the inviter id and the invite
// counter as two longs); CreatureObject::groupInviterChanged calls GroupManager first, which asks CuiConsentManager::askLocalConsent.  w18_02_group_test tests
// that chain with the two entry points of GroupInviteManager faked; here the services are the DEFAULTS, i.e. the real CuiConsentManager and the real CuiConsent window
// copied from a "/PDA.Consent" page into the game workspace:
//   * the invitation opens a window whose question is the translation of the prose "client:group_invite" with the inviter's name;
//   * Yes -> the manager's callback -> the server command `join` (no target, no parameters); No and the window's X -> `decline`; the inviter and the pending id are forgotten;
//   * a second invitation while the first window is open closes the first (deactivated, its callback dropped) and opens the new one;
//   * /join and /decline typed by the player close the pending window without answering it a second time;
//   * the auto-reject preference never opens a window; a withdrawn invitation (inviter 0) does nothing; another creature's variable is not the player's invitation.
// The bytes of the invitation are Core3's.  No assets.
#include "TestHarness.h"
#include "W1802World.h"
#include "W1904Support.h"

#include "BaselineMessages.h"
#include "Callback.h"
#include "CellProperty.h"
#include "ClientCommandQueue.h"
#include "ClientCreatureObjectTemplate.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "CommandCppFuncs.h"
#include "CommandHandlers.h"
#include "CommandTable.h"
#include "ConfigSharedObject.h"
#include "ContainerInterface.h"
#include "CreatureBuildingExternals.h"
#include "CreatureBuildingInstall.h"
#include "CreatureObject.h"
#include "CuiConsent.h"
#include "CuiConsentManager.h"
#include "CuiMediatorHost.h"
#include "CuiPreferences.h"
#include "CuiStringVariablesManager.h"
#include "CuiSystemMessageManager.h"
#include "CuiWorkspace.h"
#include "DataTableManager.h"
#include "Fatal.h"
#include "GroupInviteManager.h"
#include "MemoryBlockManager.h"
#include "NetworkIdManager.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "ProsePackageManagerClient.h"
#include "Random.h"
#include "SlotIdManager.h"
#include "Transform.h"
#include "UIButton.h"
#include "UIText.h"

#include <cstdio>
#include <exception>
#include <functional>
#include <memory>
#include <string>
#include <vector>

using namespace W1802;

namespace
{
    int64_t &g_nextId = W1802::nextId();
    Object *&g_player = W1802::playerObject();
    RecordingQueueHost *g_queue = nullptr;

    // the prose manager's seams: the objects by id, no grammar table; %TU becomes the target's name
    class ProseHost : public ProsePackageManagerClient::Host
    {
    public:
        virtual void *getObjectById(const NetworkId &id) { return NetworkIdManager::getObjectById(id); }
        virtual bool getRawMessage(const StringId &, void *, void *, Unicode::String &) { return false; }
        virtual Unicode::String process(const Unicode::String &raw, const CuiStringVariablesData &vars)
        {
            std::string t = text(raw);
            const std::string name = text(vars.targetName);
            for (size_t p = t.find("%TU"); p != std::string::npos; p = t.find("%TU", p + name.size()))
                t.replace(p, 3, name);
            return wide(t);
        }
    };

    class StringVariablesStub : public CuiStringVariablesManager::Host
    {
    public:
        virtual const void *asCreature(const void *) { return nullptr; }
        virtual Unicode::String getLocalizedName(const void *) { return Unicode::String(); }
        virtual int getCreatureGender(const void *) { return 2; }
        virtual Unicode::String getSpeciesString(const void *) { return Unicode::String(); }
        virtual Unicode::String getGameObjectTypeName(const void *) { return Unicode::String(); }
        virtual bool getPlayerTitle(const void *, Unicode::String &) { return false; }
    };

    // GameNetwork::receiveDeltasMessage: the package goes to the object
    void receiveDelta(ClientObject &object, const Core3Delta &w)
    {
        const Archive::ByteStream bytes = w.stream();
        Archive::ReadIterator ri = bytes.begin();
        const DeltasMessage message(ri);
        CHECK(message.getObjectId() == object.getNetworkId().getValue());
        object.applyDeltas(message.getPackageId(), message.getPayload());
    }

    const uint32_t kCREO = 0x4352454F;

    // CreatureObjectDeltaMessage6::updateInviterId: update 0x07, the inviter id, the invite counter
    Core3Delta inviterDelta(int64_t creature, uint64_t inviter, uint64_t counter)
    {
        Core3Delta d(creature, kCREO, 6);
        d.startUpdate(0x07);
        d.insertLong(inviter);
        d.insertLong(counter);
        d.close();
        return d;
    }

    CreatureObject *makeCreature(ClientCreatureObjectTemplate *&t)
    {
        t = new ClientCreatureObjectTemplate("object/creature/test/shared_w19_04g.iff");
        CreatureObject *creature = dynamic_cast<CreatureObject *>(t->createObject());
        if (!creature)
            return nullptr;
        creature->setNetworkId(NetworkId(nextId()++));
        if (!creature->getContainedByProperty())
            creature->addProperty(*new ContainedByProperty(*creature, nullptr));
        return creature;
    }

    // the window of the pending invitation (the manager's id is the group manager's pending id)
    CuiConsent *pendingWindow() { return CuiConsentManager::findWindow(GroupInviteManager::getPendingConsentId()); }

    void testInvitations(UIPage &tree)
    {
        std::printf("-- Core3's group invitation (CREO 6 update 7) -> GroupManager -> the real consent window; Yes / No / X / the second invitation / /join / /decline\n");
        UIPage *const workspacePage = dynamic_cast<UIPage *>(tree.GetObjectFromPath("Workspace"));
        CHECK(workspacePage != nullptr);
        if (!workspacePage)
            return;
        CuiWorkspace workspace(*workspacePage, false);
        CuiWorkspace::setGameWorkspace(&workspace);
        CuiWorkspace::installHostBridge();
        CuiConsentManager::resetForTest();

        ClientCreatureObjectTemplate *ct = nullptr;
        CreatureObject *const me = makeCreature(ct);
        CHECK(me != nullptr);
        if (!me)
            return;
        const int64_t meId = me->getNetworkId().getValue();
        g_player = me;
        g_queue->playerId = meId;
        FoundationDebug::resetWarningCount();
        me->alter(0.0f);                                                                       // the local player's first alter connects the variable callbacks (the group inviter's)
        ClientObject *const inviter = makeHolder();
        inviter->setObjectName(wide("Leia Organa"));
        const int64_t inviterId = inviter->getNetworkId().getValue();

        GroupInviteManager::resetForTest();
        GroupInviteManager::resetServices();                                                   // the defaults: CuiConsentManager::askLocalConsent / dismissLocalConsentRequest
        GroupInviteManager::install();
        CHECK(GroupInviteManager::isInstalled());
        CuiSystemMessageManager::install();
        StringVariablesStub variables;
        CuiStringVariablesManager::setHost(&variables);
        ProseHost prose;
        ProsePackageManagerClient::setHost(&prose);
        registerCommand("join", "join");
        registerCommand("decline", "decline");
        CuiPreferences::setAutoInviteReject(false);

        // ---- the invitation: the window asks with the prose "client:group_invite" and the inviter's name
        g_queue->sent.clear();
        receiveDelta(*me, inviterDelta(meId, static_cast<uint64_t>(inviterId), 1));
        CuiConsent *const first = pendingWindow();
        CHECK(first != nullptr);
        CHECK_EQ(GroupInviteManager::getPendingConsentId(), 0);
        CHECK(GroupInviteManager::getPendingInviter().getValue() == inviterId);
        if (!first)
            return;
        CHECK(first->isActive());
        CHECK(first->getClientOnly());
        CHECK(first->getPage().GetParent() == workspacePage);
        const std::string question = text(first->getQuestionText()->GetText());
        CHECK_EQ(question, localized("client", "group_invite"));
        CHECK(g_queue->sent.empty());                                                          // nothing is answered before the player does

        // ---- a second invitation while the first window is open: the first is closed (deactivated, dropped), the new one is the pending one
        receiveDelta(*me, inviterDelta(meId, static_cast<uint64_t>(inviterId), 2));
        CuiConsent *const second = pendingWindow();
        CHECK(second != nullptr && second != first);
        CHECK_EQ(GroupInviteManager::getPendingConsentId(), 1);
        CHECK(!first->isActive());
        CHECK(CuiConsentManager::findWindow(0) == nullptr);
        CHECK(second && second->isActive());
        CHECK(g_queue->sent.empty());                                                          // closing a window by dismissal answers nothing

        // ---- Yes on the new window: `join` (no target, no parameters) is queued, the inviter and the pending id are forgotten
        if (second)
            second->OnButtonPressed(second->getYesButton());
        CHECK(g_queue->hasCommand("join", 0, ""));
        ClientCommandQueue::executeClientCommands();
        CHECK_EQ(GroupInviteManager::getPendingConsentId(), -1);
        CHECK(!GroupInviteManager::getPendingInviter().isValid());
        CHECK(second && !second->isActive());
        CHECK_EQ(CuiConsentManager::getConsentCount(), static_cast<size_t>(0));

        // ---- No: `decline`
        receiveDelta(*me, inviterDelta(meId, static_cast<uint64_t>(inviterId), 3));
        CuiConsent *const third = pendingWindow();
        CHECK(third != nullptr);
        CHECK_EQ(GroupInviteManager::getPendingConsentId(), 2);
        g_queue->sent.clear();
        if (third)
            third->OnButtonPressed(third->getNoButton());
        CHECK(g_queue->hasCommand("decline", 0, ""));
        ClientCommandQueue::executeClientCommands();
        CHECK_EQ(GroupInviteManager::getPendingConsentId(), -1);

        // the window's X (CuiConsent::close before an answer) declines as well
        receiveDelta(*me, inviterDelta(meId, static_cast<uint64_t>(inviterId), 4));
        CuiConsent *const fourth = pendingWindow();
        CHECK(fourth != nullptr);
        g_queue->sent.clear();
        if (fourth)
            fourth->close();
        CHECK(g_queue->hasCommand("decline", 0, ""));
        ClientCommandQueue::executeClientCommands();
        CHECK_EQ(GroupInviteManager::getPendingConsentId(), -1);

        // ---- /join and /decline typed by the player: the server commands go out (the rows of the command table) and the pending window is closed without a second answer
        receiveDelta(*me, inviterDelta(meId, static_cast<uint64_t>(inviterId), 5));
        CuiConsent *const fifth = pendingWindow();
        CHECK(fifth != nullptr);
        g_queue->sent.clear();
        run("join", 0);
        CHECK(g_queue->find("join") != nullptr);                                               // the row itself, for Core3's JoinCommand
        CHECK(fifth && !fifth->isActive());
        CHECK_EQ(GroupInviteManager::getPendingConsentId(), -1);
        CHECK(!GroupInviteManager::getPendingInviter().isValid());
        g_queue->sent.clear();
        run("decline", 0);                                                                     // nothing pending: nothing to close
        CHECK(g_queue->find("decline") != nullptr);
        receiveDelta(*me, inviterDelta(meId, static_cast<uint64_t>(inviterId), 6));
        CuiConsent *const sixth = pendingWindow();
        CHECK(sixth != nullptr && sixth->isActive());
        run("decline", 0);
        CHECK(sixth && !sixth->isActive());
        CHECK_EQ(GroupInviteManager::getPendingConsentId(), -1);

        // ---- the auto-reject preference: no window, the server command `decline`
        CuiPreferences::setAutoInviteReject(true);
        const size_t windows = CuiConsentManager::getWidgetCount();
        g_queue->sent.clear();
        receiveDelta(*me, inviterDelta(meId, static_cast<uint64_t>(inviterId), 7));
        CHECK(g_queue->hasCommand("decline", 0, ""));
        CHECK_EQ(CuiConsentManager::getWidgetCount(), windows);
        CHECK_EQ(GroupInviteManager::getPendingConsentId(), -1);
        ClientCommandQueue::executeClientCommands();
        CuiPreferences::setAutoInviteReject(false);

        // ---- the invitation is withdrawn (inviter 0): nothing at all; another creature's variable is not the player's invitation
        g_queue->sent.clear();
        receiveDelta(*me, inviterDelta(meId, 0, 8));
        CHECK(g_queue->sent.empty() && CuiConsentManager::getWidgetCount() == windows);
        ClientCreatureObjectTemplate *ot = nullptr;
        CreatureObject *const other = makeCreature(ot);
        CHECK(other != nullptr);
        if (other)
        {
            receiveDelta(*other, inviterDelta(other->getNetworkId().getValue(), static_cast<uint64_t>(inviterId), 1));
            CHECK(CuiConsentManager::getWidgetCount() == windows && GroupInviteManager::getPendingConsentId() == -1);
            delete other;
        }

        GroupInviteManager::remove();
        CHECK(!GroupInviteManager::isInstalled());
        CuiSystemMessageManager::remove();
        CuiStringVariablesManager::setHost(nullptr);
        ProsePackageManagerClient::setHost(nullptr);
        GroupInviteManager::resetServices();
        CuiWorkspace::setGameWorkspace(nullptr);
        CuiMediatorHost::services().getGameWorkspace = nullptr;
        CuiConsentManager::resetForTest();
        g_player = nullptr;
        delete inviter;
        delete me;
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    FoundationDebug::setReportSink([](int, const char *) {});
    PerThreadData::install();
    Random::install(1);
    ConfigSharedObject::installDefaults();
    Transform::install();
    CellProperty::install();
    ObjectExternals::installContainerHooks();
    MemoryBlockManager::install(false);
    installLocalization();
    MapProvider provider;
    addSlotDefinitions(provider);
    IffSource::setProvider(&provider);
    DataTableManager::install(false);
    SlotIdManager::install("abstract/slot/slot_definition/slot_definitions.iff", true);
    bindObjectHooks();
    CreatureBuildingInstall::installCreatureBuilding();

    CommandTable::clear();
    CommandCppFuncs::install();
    CommandHandlers::install();
    RecordingQueueHost queue(4242);
    g_queue = &queue;
    ClientCommandQueue::resetForTest();
    ClientCommandQueue::setHost(&queue);
    ClientCommandQueue::install();

    UIPage *const tree = W1904::loadConsentTree();
    CHECK(tree != nullptr);
    if (tree)
    {
        try
        {
            testInvitations(*tree);
        }
        catch (const std::exception &e)
        {
            ++TestHarness::checks();
            ++TestHarness::failures();
            std::printf("FAIL invitations: exception: %s\n", e.what());
        }
    }

    CommandHandlers::remove();
    ClientCommandQueue::setHost(nullptr);
    ClientCommandQueue::resetForTest();
    IffSource::setProvider(nullptr);
    std::printf("\nw19_04_group_consent_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
