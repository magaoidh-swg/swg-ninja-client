// w18_02_group_test -- the group invitation.  Core3 invites a player by setting the creature's group inviter variable
// (CreatureObjectDeltaMessage6::updateInviterId: CREO package 6, update 0x07, the inviter id and the invite counter as two longs); the client's CreatureObject::groupInviterChanged
// calls GroupManager first.  With the preference autoInviteReject the player is told and the server command `decline` is queued; otherwise a consent
// window asks (the consent manager is not part of this test: its two entry points are the seams of GroupInviteManager and the test supplies them).  The answer queues `join` /
// `decline`; the commands /join and /decline dismiss a pending window.  Also the bank slot of the managers host.
#include "TestHarness.h"
#include "W1802World.h"

#include "BaselineMessages.h"
#include "Callback.h"
#include "CellProperty.h"
#include "ClientCommandQueue.h"
#include "ClientCreatureObjectTemplate.h"
#include "ClientGameHosts.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientStringIds.h"
#include "CommandCppFuncs.h"
#include "CommandHandlers.h"
#include "CommandTable.h"
#include "ConfigSharedObject.h"
#include "ContainerInterface.h"
#include "CreatureBuildingExternals.h"
#include "CreatureBuildingInstall.h"
#include "CreatureObject.h"
#include "CuiInventoryManager.h"
#include "CuiManagersHost.h"
#include "CuiPreferences.h"
#include "CuiStringVariablesManager.h"
#include "CuiSystemMessageManager.h"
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

    // the consent window the test stands in for (CuiConsentManager create / close)
    struct ConsentLog
    {
        ConsentLog() : callback(nullptr), nextId(40) {}
        std::vector<std::string> created;
        std::vector<int> closed;
        GroupInviteManager::ConsentCallback callback;
        int nextId;
    };
    ConsentLog g_consent;
    int fakeCreate(const Unicode::String &t, GroupInviteManager::ConsentCallback callback)
    {
        g_consent.created.push_back(text(t));
        g_consent.callback = callback;
        return ++g_consent.nextId;
    }
    void fakeClose(int id) { g_consent.closed.push_back(id); }

    struct SystemMessages
    {
        std::vector<std::string> texts;
        void onReceived(const CuiSystemMessageManager::Messages::Received::Payload &data) { texts.push_back(text(data.translated)); }
    };

    // the prose package manager's seams: the objects by id, no grammar table; the variables the package carried are recorded
    std::vector<std::string> g_proseVariables;
    class ProseHost : public ProsePackageManagerClient::Host
    {
    public:
        virtual void *getObjectById(const NetworkId &id) { return NetworkIdManager::getObjectById(id); }
        virtual bool getRawMessage(const StringId &, void *, void *, Unicode::String &) { return false; }
        virtual Unicode::String process(const Unicode::String &raw, const CuiStringVariablesData &vars)
        {
            g_proseVariables.push_back("target=" + text(vars.targetName) + "|source=" + text(vars.sourceName));
            return raw;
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
        t = new ClientCreatureObjectTemplate("object/creature/test/shared_w18_02g.iff");
        CreatureObject *creature = dynamic_cast<CreatureObject *>(t->createObject());
        if (!creature)
            return nullptr;
        creature->setNetworkId(NetworkId(nextId()++));
        if (!creature->getContainedByProperty())
            creature->addProperty(*new ContainedByProperty(*creature, nullptr));
        return creature;
    }

    // =========================================================================================================================================================== 1
    void testInvitations()
    {
        std::printf("-- Core3's group invitation (CREO 6 update 7) -> GroupManager: auto rejection, the consent window, the answer, /join and /decline\n");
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
        GroupInviteManager::resetServices();
        GroupInviteManager::install();
        CHECK(GroupInviteManager::isInstalled());
        CuiSystemMessageManager::install();
        SystemMessages messages;
        MessageDispatch::Callback callback;
        callback.connect(messages, &SystemMessages::onReceived, static_cast<CuiSystemMessageManager::Messages::Received *>(nullptr));
        StringVariablesStub variables;
        CuiStringVariablesManager::setHost(&variables);
        ProseHost prose;
        ProsePackageManagerClient::setHost(&prose);
        GroupInviteManager::services().createConsentRequest = &fakeCreate;
        GroupInviteManager::services().closeConsent = &fakeClose;
        registerCommand("join", "join");
        registerCommand("decline", "decline");

        // ---- the preference autoInviteReject: a known inviter -> the prose line and `decline`; an unknown one -> the plain line
        CuiPreferences::setAutoInviteReject(true);
        g_queue->sent.clear();
        receiveDelta(*me, inviterDelta(meId, static_cast<uint64_t>(inviterId), 1));
        CHECK_EQ(messages.texts.size(), static_cast<size_t>(1));
        if (messages.texts.size() == 1)
            CHECK(messages.texts[0] == localized("client", "group_auto_invite_reject_prose"));
        CHECK(g_queue->hasCommand("decline", 0, ""));
        CHECK(g_consent.created.empty());
        ClientCommandQueue::executeClientCommands();
        messages.texts.clear();
        g_queue->sent.clear();
        receiveDelta(*me, inviterDelta(meId, 0x7777770ull, 2));                                  // nobody known by that id
        CHECK(messages.texts.size() == 1 && messages.texts[0] == localized("client", "group_auto_invite_reject"));
        CHECK(g_queue->hasCommand("decline", 0, ""));
        ClientCommandQueue::executeClientCommands();
        // the invitation is withdrawn (inviter 0): nothing at all
        messages.texts.clear();
        g_queue->sent.clear();
        receiveDelta(*me, inviterDelta(meId, 0, 3));
        CHECK(messages.texts.empty() && g_queue->sent.empty() && g_consent.created.empty());

        // ---- the consent window: the prose "client:group_invite" with the inviter's name as the target
        CuiPreferences::setAutoInviteReject(false);
        g_proseVariables.clear();
        g_queue->sent.clear();
        receiveDelta(*me, inviterDelta(meId, static_cast<uint64_t>(inviterId), 4));
        CHECK_EQ(g_consent.created.size(), static_cast<size_t>(1));
        if (g_consent.created.size() == 1)
            CHECK(g_consent.created[0] == localized("client", "group_invite"));
        CHECK(g_proseVariables.size() == 1 && g_proseVariables[0].find("target=Leia Organa") == 0);
        CHECK_EQ(GroupInviteManager::getPendingConsentId(), 41);
        CHECK(GroupInviteManager::getPendingInviter().getValue() == inviterId);
        CHECK(g_queue->sent.empty());
        CHECK(g_consent.callback != nullptr);

        // a second invitation while the first is open: the first window is closed, the new one replaces it
        g_consent.closed.clear();
        receiveDelta(*me, inviterDelta(meId, static_cast<uint64_t>(inviterId) + 1, 5));
        CHECK(g_consent.closed.size() == 1 && g_consent.closed[0] == 41);
        CHECK_EQ(g_consent.created.size(), static_cast<size_t>(2));
        CHECK_EQ(GroupInviteManager::getPendingConsentId(), 42);
        CHECK(GroupInviteManager::getPendingInviter().getValue() == inviterId + 1);          // an inviter nobody knows: the package carries no name

        // the player answers the window: the inviter is forgotten first, then `join` is queued with no target
        g_queue->sent.clear();
        g_consent.callback(42, true);
        CHECK(g_queue->hasCommand("join", 0, ""));
        ClientCommandQueue::executeClientCommands();                                           // the client function of the row `join` finds nothing pending
        CHECK_EQ(GroupInviteManager::getPendingConsentId(), -1);
        CHECK(!GroupInviteManager::getPendingInviter().isValid());
        // a stale answer (another window's id) does nothing
        g_queue->sent.clear();
        g_consent.callback(42, false);
        CHECK(g_queue->sent.empty());

        // `decline` from the window
        receiveDelta(*me, inviterDelta(meId, static_cast<uint64_t>(inviterId), 6));
        CHECK_EQ(GroupInviteManager::getPendingConsentId(), 43);
        g_queue->sent.clear();
        g_consent.callback(43, false);
        CHECK(g_queue->hasCommand("decline", 0, ""));
        ClientCommandQueue::executeClientCommands();
        CHECK_EQ(GroupInviteManager::getPendingConsentId(), -1);

        // /join and /decline typed by the player: the server commands go out (the rows are sent like any command) and the client dismisses the pending window
        receiveDelta(*me, inviterDelta(meId, static_cast<uint64_t>(inviterId), 7));
        CHECK_EQ(GroupInviteManager::getPendingConsentId(), 44);
        g_consent.closed.clear();
        g_queue->sent.clear();
        run("join", 0);
        CHECK(g_queue->find("join") != nullptr);                                               // the row itself, for Core3's JoinCommand
        CHECK(g_consent.closed.size() == 1 && g_consent.closed[0] == 44);
        CHECK_EQ(GroupInviteManager::getPendingConsentId(), -1);
        CHECK(!GroupInviteManager::getPendingInviter().isValid());
        g_consent.closed.clear();
        run("decline", 0);                                                                     // nothing pending: nothing to close
        CHECK(g_consent.closed.empty());
        receiveDelta(*me, inviterDelta(meId, static_cast<uint64_t>(inviterId), 8));
        CHECK_EQ(GroupInviteManager::getPendingConsentId(), 45);
        run("decline", 0);
        CHECK(g_consent.closed.size() == 1 && g_consent.closed[0] == 45);
        CHECK_EQ(GroupInviteManager::getPendingConsentId(), -1);

        // another creature's variable is not the player's invitation
        ClientCreatureObjectTemplate *ot = nullptr;
        CreatureObject *const other = makeCreature(ot);
        CHECK(other != nullptr);
        if (other)
        {
            const size_t created = g_consent.created.size();
            g_queue->sent.clear();
            receiveDelta(*other, inviterDelta(other->getNetworkId().getValue(), static_cast<uint64_t>(inviterId), 1));
            CHECK(g_consent.created.size() == created && GroupInviteManager::getPendingConsentId() == -1);
            delete other;
        }

        // the manager removed: the hook goes back to the logging default (nothing is asked, nothing is declined)
        GroupInviteManager::remove();
        CHECK(!GroupInviteManager::isInstalled());

        callback.disconnect(messages, &SystemMessages::onReceived, static_cast<CuiSystemMessageManager::Messages::Received *>(nullptr));
        CuiSystemMessageManager::remove();
        CuiStringVariablesManager::setHost(nullptr);
        ProsePackageManagerClient::setHost(nullptr);
        GroupInviteManager::resetServices();
        g_player = nullptr;
        delete inviter;
        delete me;
    }

    // =========================================================================================================================================================== 2
    void testBankSlot()
    {
        std::printf("-- the managers host: getCreatureAppearanceInventory is the creature's \"bank\" slot (CuiInventoryManager::isNestedEquipped keeps bank objects out of the equipment)\n");
        ClientGameHosts::installManagersHost();
        CuiManagersHost &host = CuiManagersHost::get();
        ClientCreatureObjectTemplate *ct = nullptr;
        CreatureObject *const me = makeCreature(ct);
        CHECK(me != nullptr);
        if (!me)
            return;
        addSlots(*me, std::vector<const char *>{ "inventory", "datapad", "bank" });
        ClientObject *const bank = makeHolder();
        ClientObject *const inventory = makeHolder();
        setArrangements(*bank, std::vector<const char *>{ "bank" });
        setArrangements(*inventory, std::vector<const char *>{ "inventory" });
        offlineFlag() = true;
        CHECK(ContainerInterface::transferItemToSlottedContainer(*me, *bank, 0));
        CHECK(ContainerInterface::transferItemToSlottedContainer(*me, *inventory, 0));
        offlineFlag() = false;
        CHECK(host.getCreatureAppearanceInventory(me) == bank);
        CHECK(host.getCreatureInventory(me) == inventory);
        CHECK(host.getCreatureAppearanceInventory(nullptr) == nullptr);
        CHECK(host.getCreatureAppearanceInventory(bank) == nullptr);                           // not a creature

        // what it is for: the bank (and what is in it) is not "equipped"; a worn item is
        ClientObject *const coins = makeHolder();
        VolumeContainer *const volume = new VolumeContainer(*bank, 100);
        bank->addProperty(*volume);
        VolumeContainmentProperty *const vcp = ContainerInterface::getVolumeContainmentProperty(*coins);
        if (vcp)
            vcp->setVolume(1);
        else
            coins->addProperty(*new VolumeContainmentProperty(*coins, 1));
        offlineFlag() = true;
        CHECK(ContainerInterface::transferItemToVolumeContainer(*bank, *coins));
        offlineFlag() = false;
        CHECK(!CuiInventoryManager::isNestedEquipped(*bank, me, false));                       // the bank itself: specialsReturn (false)
        CHECK(CuiInventoryManager::isNestedEquipped(*bank, me, true));
        CHECK(!CuiInventoryManager::isNestedEquipped(*coins, me, false));                      // inside the bank: its immediate parent is the bank
        ClientGameHosts::removeManagersHost();
        delete coins;
        delete inventory;
        delete bank;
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

    const auto guarded = [](const char *name, const std::function<void()> &section) {
        try
        {
            section();
        }
        catch (const std::exception &e)
        {
            ++TestHarness::checks();
            ++TestHarness::failures();
            std::printf("FAIL %s: exception: %s\n", name, e.what());
        }
    };
    guarded("invitations", []() { testInvitations(); });
    guarded("bank slot", []() { testBankSlot(); });

    CommandHandlers::remove();
    ClientCommandQueue::setHost(nullptr);
    ClientCommandQueue::resetForTest();
    IffSource::setProvider(nullptr);
    std::printf("\nw18_02_group_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
