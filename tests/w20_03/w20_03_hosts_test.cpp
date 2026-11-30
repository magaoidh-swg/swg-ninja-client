// w20_03_hosts_test.cpp -- the production hosts over a scripted game world whose player creature holds a real PlayerObject in its "ghost" slot.  The hosts
// forward the PlayerObject functions to the members of the class, so the commands reach the server through
// the real ClientCommandQueue (the recording queue host stands for the connection), and the data the screens read is the object's:
//   * the character sheet host: requestBiography (once for the local player) / requestBadges, the played seconds, food and drink,
//   * the community window host: the six flag toggles, the title, the spoken language, the biography store (setBiography) and the personal match making id,
//   * the chat host: the language skill mods and the away from keyboard flag, the world overlay description (the flag bits, the privilege byte),
//   * the match making manager's creature info (personalId = the +0x42c bits, NOT the +0x458 ones the flag tests read),
//   * the prose variable %K (title) of CuiStringVariablesManager::process, case 9: the localized title of the creature's PlayerObject (+0x414),
//   * the datapad's quest hooks (DatapadExternals defaults) over the PlayerObject's quest members.
// The expectations are derived by hand from the behaviour of the original client; no assets are needed.
#include "W2003Support.h"
#include "ResourceTestSupport.h"

#include "Callback.h"
#include "ClientCommandQueue.h"
#include "ClientScreenHosts.h"
#include "Command.h"
#include "CommandTable.h"
#include "CommunityManagerBinding.h"
#include "ConfigFile.h"
#include "CreationPlayerBindings.h"
#include "CuiChatHost.h"
#include "CuiOverlayHost.h"
#include "CuiStringVariablesData.h"
#include "CuiStringVariablesManager.h"
#include "DatapadExternals.h"
#include "Game.h"
#include "MatchMakingManager.h"
#include "NetworkScene.h"
#include "ObjectNotification.h"
#include "ScreenHostsInternal.h"
#include "StubGraphicsApi.h"
#include "SwgCuiCharacterHost.h"
#include "SwgCuiCommunityHost.h"
#include "SwgCuiCreationHost.h"
#include "UnicodeUtils.h"

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

using namespace W2003;

namespace
{
    void registerCommand(const char *name)
    {
        Command c;
        c.m_commandName = name;
        c.m_commandHash = Crc::normalizeAndCalculate(name);
        c.m_defaultPriority = Command::CP_Default;
        c.m_visibleToClients = 1;
        c.m_targetType = 0;
        const_cast<CommandTable::CommandMap &>(CommandTable::getCommandMap())[c.m_commandHash] = c;
    }

    // a fresh recording connection (the queue sends one command at a time, so every check starts from an idle queue)
    ResTest::RecordingQueueHost *g_queue = nullptr;
    void freshQueue()
    {
        ClientCommandQueue::setHost(nullptr);
        ClientCommandQueue::resetForTest();
        delete g_queue;
        g_queue = new ResTest::RecordingQueueHost;
        ClientCommandQueue::setHost(g_queue);
        ClientCommandQueue::install();
        // the commands the player object sends (the client's own table lists them all)
        const char *const commands[] = { "requestBiography", "requestBadges", "setBiography", "anon", "lfg", "rolePlay", "newbiehelper", "toggleAwayFromKeyBoard",
            "toggleDisplayingFactionRank", "setCurrentSkillTitle", "setSpokenLanguage" };
        for (size_t i = 0; i < sizeof(commands) / sizeof(commands[0]); ++i)
            registerCommand(commands[i]);
    }
    size_t sentCount() { return g_queue->sent.size(); }

    uint32_t crcOf(const char *name) { return Crc::normalizeAndCalculate(name); }

    struct World
    {
        Ghost ghost;
        NetworkScene scene;
        World() : scene("w20_03")
        {
            ghost = makeGhost(9100, 9101, true);
            ghost.creature->setObjectName(Unicode::narrowToWide("Player One"));
            scene.setPlayer(ghost.creature);
            Game::setScene(&scene);
        }
        ~World()
        {
            Game::setScene(nullptr);
            destroy(ghost);
        }
    };

    void testWorldHooks(World &w)
    {
        std::printf("-- Game::getPlayerObject over the creature's ghost slot, the bound PlayerObject hooks\n");
        CHECK(Game::getPlayer() == w.ghost.creature);
        CHECK(Game::getPlayerCreature() == w.ghost.creature);
        CHECK(Game::getPlayerObject() == w.ghost.player);
        CHECK(w.ghost.creature->getPlayerObject() == w.ghost.player);
    }

    void testCharacterHost(World &w)
    {
        std::printf("-- the character sheet host: PlayerObject::requestBiography (once for the local player) / requestBadges and the food accessors\n");
        SwgCuiCharacterHost &host = SwgCuiCharacterHost::get();
        CHECK(ScreenHostsInternal::isCharacterHostInstalled());
        CHECK(host.hasPlayerGhost());

        freshQueue();
        host.requestBiography();
        CHECK_EQ(sentCount(), static_cast<size_t>(1));
        if (sentCount() == 1)
        {
            CHECK_EQ(g_queue->sent[0].hash, crcOf("requestBiography"));
            CHECK_EQ(g_queue->sent[0].target, 9100);          // the creature that holds the ghost, not the ghost
            CHECK(g_queue->sent[0].params.empty());
        }
        freshQueue();
        host.requestBiography();                               // the local player asks once
        host.requestBiography();
        CHECK_EQ(sentCount(), static_cast<size_t>(0));
        freshQueue();
        host.requestBadges();
        CHECK_EQ(sentCount(), static_cast<size_t>(1));
        if (sentCount() == 1)
        {
            CHECK_EQ(g_queue->sent[0].hash, crcOf("requestBadges"));
            CHECK_EQ(g_queue->sent[0].target, 9100);
        }
        freshQueue();
        host.requestBadges();                                  // every time
        CHECK_EQ(sentCount(), static_cast<size_t>(1));

        // the ghost's data: played seconds = the variable + the truncated timer, food / drink / force power
        Archive::ByteStream s = header(9);
        Archive::put(s, static_cast<int32_t>(7200));
        w.ghost.player->applyDeltas(ClientObject::PI_shared, s);
        w.ghost.player->alterPlayer(61.9f);
        setInt(*w.ghost.player, ClientObject::PI_firstParentClientServerNp, 10, 40);
        setInt(*w.ghost.player, ClientObject::PI_firstParentClientServerNp, 11, 100);
        setInt(*w.ghost.player, ClientObject::PI_firstParentClientServerNp, 12, 55);
        setInt(*w.ghost.player, ClientObject::PI_firstParentClientServerNp, 13, 120);
        SwgCuiCharacterGhostInfo info;
        CHECK(host.getPlayerGhostInfo(info));
        CHECK_EQ(info.playedTime, 7261);
        CHECK(info.food == 40 && info.foodMax == 100 && info.drink == 55 && info.drinkMax == 120);
        CHECK(!info.biographyRetrieved);
        w.ghost.player->setBiography(Unicode::narrowToWide("A hunter"), false);
        w.ghost.player->setBiographyRetrieved(true);
        CHECK(host.getPlayerGhostInfo(info));
        CHECK(info.biographyRetrieved && Unicode::wideToNarrow(info.biography) == "A hunter");
    }

    void testCommunityHost(World &w)
    {
        std::printf("-- the community window host: the toggles, setTitle, setSpokenLanguage, setBiography\n");
        SwgCuiCommunityHost &host = SwgCuiCommunityHost::get();
        CHECK(ScreenHostsInternal::isCommunityHostInstalled());
        struct Toggle { SwgCuiCommunityHost::Flag flag; const char *command; };
        const Toggle toggles[] = {
            { SwgCuiCommunityHost::F_lookingForGroup, "lfg" }, { SwgCuiCommunityHost::F_searchable, "anon" }, { SwgCuiCommunityHost::F_helper, "newbiehelper" },
            { SwgCuiCommunityHost::F_rolePlay, "rolePlay" }, { SwgCuiCommunityHost::F_awayFromKeyBoard, "toggleAwayFromKeyBoard" },
            { SwgCuiCommunityHost::F_displayingFactionRank, "toggleDisplayingFactionRank" } };
        for (unsigned i = 0; i < sizeof(toggles) / sizeof(toggles[0]); ++i)
        {
            freshQueue();
            host.toggleFlag(toggles[i].flag);
            CHECK_EQ(sentCount(), static_cast<size_t>(1));
            if (sentCount() == 1)
            {
                CHECK_EQ(g_queue->sent[0].hash, crcOf(toggles[i].command));
                CHECK_EQ(g_queue->sent[0].target, 0);
                CHECK(g_queue->sent[0].params.empty());
            }
        }

        // the title: the unchanged one sends nothing
        freshQueue();
        host.setPlayerTitle("");
        CHECK_EQ(sentCount(), static_cast<size_t>(0));
        host.setPlayerTitle("combat_brawler_novice");
        CHECK_EQ(sentCount(), static_cast<size_t>(1));
        if (sentCount() == 1)
        {
            CHECK_EQ(g_queue->sent[0].hash, crcOf("setCurrentSkillTitle"));
            CHECK(g_queue->sent[0].params == "combat_brawler_novice");
        }
        setTitle(*w.ghost.player, "combat_brawler_novice");
        CHECK(host.getPlayerTitle() == "combat_brawler_novice");

        // the spoken language: the current language is 0, so the id 1 is "unchanged" and the id 2 is sent
        freshQueue();
        host.setPlayerSpokenLanguage(1);
        CHECK_EQ(sentCount(), static_cast<size_t>(0));
        host.setPlayerSpokenLanguage(2);
        CHECK_EQ(sentCount(), static_cast<size_t>(1));
        if (sentCount() == 1)
        {
            CHECK_EQ(g_queue->sent[0].hash, crcOf("setSpokenLanguage"));
            CHECK(g_queue->sent[0].params == "2");
        }
        setInt(*w.ghost.player, ClientObject::PI_firstParentClientServerNp, 9, 3);
        CHECK_EQ(host.getPlayerSpokenLanguage(), 3);

        // the biography: the changed text goes out, the object stores it; "have" needs the retrieved flag
        freshQueue();
        Unicode::String text = Unicode::narrowToWide("Born on Tatooine.");
        host.setPlayerBiography(text, true);
        CHECK_EQ(sentCount(), static_cast<size_t>(1));
        if (sentCount() == 1)
        {
            CHECK_EQ(g_queue->sent[0].hash, crcOf("setBiography"));
            CHECK(g_queue->sent[0].params == "Born on Tatooine.");
        }
        CHECK(w.ghost.player->getBiography() == text);
        Unicode::String have;
        w.ghost.player->setBiographyRetrieved(false);
        CHECK(!host.haveBiography(have));
        w.ghost.player->setBiographyRetrieved(true);
        CHECK(host.haveBiography(have) && have == text);
        freshQueue();
        host.setPlayerBiography(text, true);                     // unchanged: no command
        host.setPlayerBiography(Unicode::narrowToWide("x"), false);
        CHECK_EQ(sentCount(), static_cast<size_t>(0));

        // the personal id is the +0x42c bit set (variable +0x420), the flags come from the +0x458 ones
        Archive::ByteStream s = header(6);
        Archive::put(s, static_cast<uint32_t>(4));
        Archive::put(s, static_cast<uint32_t>(0x10));
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, static_cast<uint32_t>(0));
        w.ghost.player->applyDeltas(ClientObject::PI_shared, s);
        MatchMakingId id;
        CHECK(host.getPlayerPersonalMatchMakingId(id));
        CHECK(id.isBitSet(static_cast<MatchMakingId::Bit>(4)) && !id.isBitSet(static_cast<MatchMakingId::Bit>(0)));
    }

    void testChatAndOverlayHosts(World &w)
    {
        std::printf("-- the chat host (languages, away from keyboard) and the world overlay description\n");
        CuiChatHost &chat = CuiChatHost::get();
        CHECK(chat.hasPlayerObject());
        setSkillMod(*w.ghost.creature, "speak_basic", 3, 0, 1);
        setSkillMod(*w.ghost.creature, "comp_basic", 0, 0, 2);
        setSkillMod(*w.ghost.creature, "language_all_comprehend", 1, 1, 3);
        CHECK(chat.playerSpeaksLanguage(1) && !chat.playerSpeaksLanguage(2));
        CHECK(!chat.playerComprehendsLanguage(1));                // "comp_basic" is present with 0: the all-languages mod is not consulted
        CHECK(chat.playerComprehendsLanguage(3));                 // absent: the fallback applies
        CHECK_EQ(chat.getPlayerSpokenLanguage(), 3u);

        CHECK(!chat.creatureIsAwayFromKeyBoard(w.ghost.creature));
        setMatchBits(*w.ghost.player, (1u << 7) | (1u << 1) | (1u << 8));    // afk, helper, link dead
        CHECK(chat.creatureIsAwayFromKeyBoard(w.ghost.creature));

        setPrivilege(*w.ghost.player, 2);
        CuiOverlay::ObjectInfo info;
        CHECK(CuiOverlay::CuiOverlayHost::get().describe(w.ghost.creature, info));
        CHECK(info.hasPlayerObject);
        CHECK(info.player.awayFromKeyBoard && info.player.helper && info.player.linkDead);
        CHECK(!info.player.lookingForGroup && !info.player.displayingFactionRank);
        CHECK_EQ(static_cast<int>(info.player.privilege), 2);
    }

    void testMatchMakingBinding(World &w)
    {
        std::printf("-- CommunityManagerBinding: MatchMakingManager's creature info reads PlayerObject::getMatchMakingPersonalId (the +0x42c bits)\n");
        CommunityManagerBinding::installHosts();
        MatchMakingManager::Host *const host = MatchMakingManager::getHost();
        CHECK(host != nullptr);
        if (!host)
            return;
        // the flags (+0x458) say "role play" (bit 2), the personal id (+0x42c) has the profile bit 4 and 100 set
        setMatchBits(*w.ghost.player, 1u << 2);
        Archive::ByteStream s = header(6);
        Archive::put(s, static_cast<uint32_t>(4));
        Archive::put(s, static_cast<uint32_t>(1u << 4));
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, static_cast<uint32_t>(0));
        w.ghost.player->applyDeltas(ClientObject::PI_shared, s);
        MatchMakingManager::CreatureInfo info;
        CHECK(host->getCreatureInfo(w.ghost.creature, info));
        CHECK_EQ(info.id.getValue(), 9100);
        CHECK(info.personalId.isBitSet(static_cast<MatchMakingId::Bit>(4)));
        CHECK(!info.personalId.isBitSet(static_cast<MatchMakingId::Bit>(2)));      // the bit of the flags set is not the personal id
        // the local player's flag tests (MatchMakingManager::isRolePlay -> PlayerObject) read the +0x458 bits
        MatchMakingId local;
        CHECK(host->getConstPlayerMatchMakingId(local));
        CHECK(local.isBitSet(static_cast<MatchMakingId::Bit>(2)) && !local.isBitSet(static_cast<MatchMakingId::Bit>(4)));
        CHECK(MatchMakingManager::isRolePlay() && !MatchMakingManager::isAnonymous());
    }

    void testTitleVariable(World &w)
    {
        std::printf("-- the prose variable %%K (CuiStringVariablesManager::process case 9): the creature's PlayerObject localized title (+0x414)\n");
        // the callbacks ask CuiSkillManager::localizeSkillTitle; a stand-in answers
        PlayerObject::hooks().localizeSkillTitle = [](const std::string &title, Unicode::String &localized) -> bool
        {
            if (title.empty())
            {
                localized.clear();
                return false;
            }
            localized = Unicode::narrowToWide("Title<" + title + ">");
            return true;
        };
        setTitle(*w.ghost.player, "combat_marksman_novice");
        CHECK(Unicode::wideToNarrow(w.ghost.player->getLocalizedTitle()) == "Title<combat_marksman_novice>");
        CuiStringVariablesData data;
        data.source = const_cast<Object *>(static_cast<const Object *>(w.ghost.creature));
        Unicode::String result;
        CuiStringVariablesManager::process(Unicode::narrowToWide("[%KU]"), data, result);
        CHECK(Unicode::wideToNarrow(result) == "[Title<combat_marksman_novice>]");
        // a creature without a PlayerObject appends nothing
        ClientCreatureObjectTemplate bareTemplate("object/creature/test/shared_w20_03_bare.iff");
        CreatureObject *const bare = dynamic_cast<CreatureObject *>(bareTemplate.createObject());
        bare->setNetworkId(NetworkId(9300));
        data.source = bare;
        CuiStringVariablesManager::process(Unicode::narrowToWide("[%KU]"), data, result);
        CHECK(Unicode::wideToNarrow(result) == "[]");
        delete bare;
        setTitle(*w.ghost.player, "");
        data.source = const_cast<Object *>(static_cast<const Object *>(w.ghost.creature));
        CuiStringVariablesManager::process(Unicode::narrowToWide("[%KU]"), data, result);
        CHECK(Unicode::wideToNarrow(result) == "[]");                // the title was cleared: the localized one too (an empty title clears it)
    }

    void testBiographyEditorBindings(World &w)
    {
        std::printf("-- CreationPlayerBindings: the hooks of the administrator's biography editor\n");
        CreationPlayerBindings::installBiographyEditor();
        SwgCuiCreationHost::Services &c = SwgCuiCreationHost::services();
        CHECK(c.findPlayerObject && c.isNetworkIdValid && c.getPlayerCreature && c.getCreatureLocalizedName && c.playerHaveBiography && c.playerGetBiography &&
              c.playerSetHaveBiography && c.enqueueCommandTarget);
        if (!(c.findPlayerObject && c.isNetworkIdValid && c.getPlayerCreature && c.getCreatureLocalizedName && c.playerHaveBiography && c.playerGetBiography &&
              c.playerSetHaveBiography && c.enqueueCommandTarget))
            return;
        CHECK(c.findPlayerObject(9100) == w.ghost.player);              // the creature's id: its PlayerObject
        CHECK(c.findPlayerObject(9101) == nullptr);                     // the id of the PlayerObject itself is no creature
        CHECK(c.findPlayerObject(424242) == nullptr && c.findPlayerObject(0) == nullptr);
        CHECK(c.isNetworkIdValid(9100) && c.isNetworkIdValid(424242) && !c.isNetworkIdValid(0));      // tests the id, not the object
        CHECK(c.getPlayerCreature(w.ghost.player) == w.ghost.creature);
        CHECK(Unicode::wideToNarrow(c.getCreatureLocalizedName(w.ghost.creature)) == "Player One");
        w.ghost.player->setBiography(Unicode::narrowToWide("Admin edited."), false);
        w.ghost.player->setBiographyRetrieved(false);
        CHECK(!c.playerHaveBiography(w.ghost.player));
        c.playerSetHaveBiography(w.ghost.player, true);
        CHECK(c.playerHaveBiography(w.ghost.player) && w.ghost.player->isBiographyRetrieved());
        CHECK(Unicode::wideToNarrow(c.playerGetBiography(w.ghost.player)) == "Admin edited.");
        freshQueue();
        c.enqueueCommandTarget(crcOf("requestBiography"), 9100, Unicode::String());
        CHECK_EQ(sentCount(), static_cast<size_t>(1));
        if (sentCount() == 1)
            CHECK(g_queue->sent[0].hash == crcOf("requestBiography") && g_queue->sent[0].target == 9100);
        CreationPlayerBindings::removeBiographyEditor();
        CHECK(!SwgCuiCreationHost::services().findPlayerObject && !SwgCuiCreationHost::services().enqueueCommandTarget);
    }

    void testDatapadQuestHooks(World &w)
    {
        std::printf("-- DatapadExternals defaults over the PlayerObject quest members\n");
        DatapadExternals::resetHooks();
        DatapadExternals::hooks().getPlayerObject = []() -> PlayerObject * { return Game::getPlayerObject(); };
        setBitArray(*w.ghost.player, 5, std::vector<uint8_t>(1, 0x04));
        setBitArray(*w.ghost.player, 4, std::vector<uint8_t>(1, 0x01));
        QuestEntry entry;
        entry.crc = 0xabcd;
        entry.flags = 0;
        entry.stepsA = 0x0002;
        entry.stepsB = 0x0004;
        setQuests(*w.ghost.player, std::vector<QuestEntry>(1, entry));
        DatapadExternals::Hooks &h = DatapadExternals::hooks();
        CHECK(h.questIsActive(2) && !h.questIsActive(0));
        CHECK(h.questIsCompleted(0) && !h.questIsCompleted(2));
        CHECK(h.questIsInProgress(0xabcd) && !h.questIsInProgress(0x1111));
        CHECK(h.questHasActiveTask(0xabcd, 1) && !h.questHasActiveTask(0xabcd, 0));
        CHECK(h.questTaskIsComplete(0xabcd, 2) && !h.questTaskIsComplete(0xabcd, 1));
        CHECK_EQ(h.questPlayedTime(), 7261);                           // the character host test set 7200 + a timer of 61.9
        DatapadExternals::resetHooks();
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    try
    {
        FoundationDebug::setThrowOnFatal(true);
        FoundationDebug::setReportSink([](int, const char *text) { std::printf("REPORT %s\n", text); });
        {   // the retail client runs the x87 in 24 bit precision
            unsigned int cw = 0;
            _controlfp_s(&cw, _PC_24, _MCW_PC);
        }
        PerThreadData::install();
        Transform::install();
        MemoryBlockManager::install(false);
        ObjectExternals::resetHooks();
        Object::install(false);
        StubGraphicsApi::install();
        ResTest::installLocalization();
        ClientObjectExternals::resetHooks();
        ResTest::installIdHooks();
        CreatureBuildingInstall::installCreatureBuilding();
        Callback::install();
        struct CountingNotification : public ObjectNotification
        {
            virtual void addToWorld(Object &) const {}
        };
        ClientObjectExternals::hooks().getTangibleNotification = []() -> const ObjectNotification * { static CountingNotification n; return &n; };
        ClientObjectExternals::hooks().volumeContainerRecalculate = [](Property *) {};
        ClientObjectExternals::hooks().getPlayer = []() -> Object * { return Game::getPlayer(); };
        ClientObjectExternals::hooks().getSinglePlayer = []() { return Game::getSinglePlayer(); };
        ObjectExternals::hooks().alterSchedulerRemoveObject = [](Object *) {};
        ObjectExternals::hooks().getWorldCellProperty = []() -> CellProperty * { return nullptr; };
        ObjectExternals::hooks().containedByPropertyGetContainedBy = [](const ContainedByProperty *p) -> Object * { return NetworkIdManager::getObjectById(p->getContainedByNetworkId()); };
        CommandTable::clear();

        DataTableManager::install(false);
        installFiles();                                           // the slot definitions ("ghost") and the language table through IffSource
        GameLanguageManager::install();
        ConfigFile config;
        config.loadString("[ClientGame]\nprofanityFiltered=1\n", "", "w20_03");
        ClientScreenHosts::installAll(&config);

        // the PlayerObject hooks GroundHudBindings::bindPlayerObjectCallbacks binds
        PlayerObject::hooks().isLocalPlayerObject = [](const PlayerObject &p) { return Game::getPlayerObject() == &p; };
        PlayerObject::hooks().getGameInstallArgument = []() { return Game::getInstallArgument(); };

        {
            World world;
            testWorldHooks(world);
            testCharacterHost(world);
            testCommunityHost(world);
            testChatAndOverlayHosts(world);
            testMatchMakingBinding(world);
            testTitleVariable(world);
            testBiographyEditorBindings(world);
            testDatapadQuestHooks(world);
        }
        ClientScreenHosts::removeAll();
        ClientCommandQueue::setHost(nullptr);
        ClientCommandQueue::resetForTest();
        IffSource::setProvider(nullptr);
    }
    catch (const std::exception &e)
    {
        std::printf("EXCEPTION %s\n", e.what());
        return 2;
    }
    std::printf("w20_03_hosts_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
