// w20_03_player_profile_test.cpp -- behaviour tests of the PlayerObject profile functions that are members of the class: the
// biography / badge requests, the role play / match making flags and their toggles, the title and the spoken language, the draft schematic / experience / force power
// accessors, the privilege flags and the quest queries, plus the CreatureObject forwards and the DraftSchematicsChanged emit.
//
// The expectations are derived by hand -- never from the code under test:
//   * the flag tests are BitSet128::test of the bits of the +0x44c variable (value at +0x458): bit 0x7f, bit 2, bit 1, bit 0,
//     bit 7, bit 9, bit 8;
//   * the toggles ("anon", "rolePlay", "newbiehelper", "lfg", "toggleAwayFromKeyBoard", "toggleDisplayingFactionRank")
//     compare their object with Game::getPlayerObject and enqueue the command with NetworkId::cms_invalid and the empty string; the last two
//     also need Game's install argument to be 0;
//   * the biography request sets the byte at +0x410 BEFORE it looks for the holding creature, so the local player never asks twice, creature or not; the badge
//     request has no such byte;
//   * the spoken language setter sends "setSpokenLanguage" when (current language == 0 ? 1 : 0) != id, and only for a valid id;
//   * the comprehension test falls back to the skill mod "language_all_comprehend" only when the language's own mod is ABSENT (the lookup returned the end iterator);
//   * the quest task mask is a 32 bit shift: the task number is taken modulo 32 (and as a byte), the entry tests only the low 16 bits.
// The wire packages are written by hand in the layouts of the constructors.  No client assets are needed.
#include "W2003Support.h"

#include "ContainerInterface.h"
#include "Transceiver.h"

#include <cstdint>
#include <cstdio>
#include <exception>
#include <string>
#include <vector>

using namespace W2003;

namespace
{
    // ---- tests ---------------------------------------------------------------------------------------------------------------------------------------------------------------
    void testPackageIndexes()
    {
        std::printf("-- the package variable indexes this test writes (the order of the constructor)\n");
        bindHooks();
        Ghost g = makeGhost(5000, 5001, true);
        CHECK_EQ(g.player->getPackage(ClientObject::PI_shared)->getVariableCount(), static_cast<size_t>(10));     // 5 of the IntangibleObject chain + matchmaking, profile, title, birth date, played time
        CHECK_EQ(g.player->getPackage(ClientObject::PI_sharedNp)->getVariableCount(), static_cast<size_t>(2));
        setMatchBits(*g.player, 0x81);
        setInt(*g.player, ClientObject::PI_firstParentClientServerNp, 9, 3);
        setPrivilege(*g.player, 2);
        setTitle(*g.player, "title_x");
        CHECK(g.player->getMatchmakingBits().test(0) && g.player->getMatchmakingBits().test(7));
        CHECK_EQ(g.player->getLanguage(), 3);
        CHECK_EQ(static_cast<int>(g.player->getPrivilegeFlag()), 2);
        CHECK(g.player->getTitle() == "title_x");
        destroy(g);
    }

    void testFlags()
    {
        std::printf("-- the flag tests and the bit set accessor\n");
        bindHooks();
        Ghost g = makeGhost(5010, 5011, true);
        PlayerObject &p = *g.player;
        struct Row { unsigned bit; bool (PlayerObject::*test)() const; const char *name; };
        const Row rows[] = {
            { 0x7f, &PlayerObject::isAnonymous, "isAnonymous" },
            { 2, &PlayerObject::isRolePlay, "isRolePlay" },
            { 1, &PlayerObject::isHelper, "isHelper" },
            { 0, &PlayerObject::isLookingForGroup, "isLookingForGroup" },
            { 7, &PlayerObject::isAwayFromKeyBoard, "isAwayFromKeyBoard" },
            { 9, &PlayerObject::isDisplayingFactionRank, "isDisplayingFactionRank" },
            { 8, &PlayerObject::isLinkDead, "isLinkDead" } };
        const unsigned count = sizeof(rows) / sizeof(rows[0]);
        for (unsigned set = 0; set < count + 3; ++set)
        {
            // one bit at a time (the three extra rounds set bits no test looks at: 3, 0x40 and none)
            unsigned bit = set < count ? rows[set].bit : (set == count ? 3u : (set == count + 1 ? 0x40u : 0x20u));
            uint32_t words[4] = { 0, 0, 0, 0 };
            if (set != count + 2)
                words[bit >> 5] = 1u << (bit & 31);
            setMatchBits(p, words[0], words[1], words[2], words[3]);
            for (unsigned i = 0; i < count; ++i)
            {
                const bool expected = set < count && set == i;
                CHECK((p.*rows[i].test)() == expected);
                if ((p.*rows[i].test)() != expected)
                    std::printf("   %s with only bit 0x%x set: %d\n", rows[i].name, bit, (p.*rows[i].test)() ? 1 : 0);
            }
        }
        // all of them at once
        setMatchBits(p, 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu);
        for (unsigned i = 0; i < count; ++i)
            CHECK((p.*rows[i].test)());

        // hands out the +0x42c bits (the profile bit set of variable +0x420), not the +0x458 ones the flag tests read
        Archive::ByteStream s = header(6);
        Archive::put(s, static_cast<uint32_t>(4));
        Archive::put(s, static_cast<uint32_t>(0x10));
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, static_cast<uint32_t>(0x80000000u));
        p.applyDeltas(ClientObject::PI_shared, s);
        CHECK(p.getMatchMakingPersonalId().test(4) && p.getMatchMakingPersonalId().test(127) && !p.getMatchMakingPersonalId().test(0));
        CHECK(&p.getMatchMakingPersonalId() == &p.getProfileBits());
        CHECK(p.getMatchmakingBits().dwords[0] == 0xffffffffu);
        destroy(g);
    }

    void testToggles()
    {
        std::printf("-- the toggles: only the local player's own object; the last two also need the install argument 0\n");
        bindHooks();
        Ghost local = makeGhost(5020, 5021, true);
        Ghost other = makeGhost(5030, 5031, true);
        g_local = local.player;
        struct Toggle { void (PlayerObject::*toggle)() const; const char *command; bool needsInstallArgument; };
        const Toggle toggles[] = {
            { &PlayerObject::toggleAnonymous, "anon", false },
            { &PlayerObject::toggleRolePlay, "rolePlay", false },
            { &PlayerObject::toggleHelper, "newbiehelper", false },
            { &PlayerObject::toggleLookingForGroup, "lfg", false },
            { &PlayerObject::toggleAwayFromKeyBoard, "toggleAwayFromKeyBoard", true },
            { &PlayerObject::toggleDisplayingFactionRank, "toggleDisplayingFactionRank", true } };
        for (unsigned i = 0; i < sizeof(toggles) / sizeof(toggles[0]); ++i)
        {
            const Toggle &t = toggles[i];
            g_installArgument = 0;
            g_sent.clear();
            (local.player->*t.toggle)();
            CHECK_EQ(g_sent.size(), static_cast<size_t>(1));
            if (g_sent.size() == 1)
            {
                CHECK_EQ(g_sent[0].crc, crcOf(t.command));
                CHECK_EQ(g_sent[0].target, 0);                    // NetworkId::cms_invalid
                CHECK(g_sent[0].params.empty());
            }
            g_sent.clear();
            (other.player->*t.toggle)();                          // another player's object: nothing
            CHECK(g_sent.empty());
            g_installArgument = 1;
            (local.player->*t.toggle)();
            CHECK_EQ(g_sent.size(), t.needsInstallArgument ? static_cast<size_t>(0) : static_cast<size_t>(1));
        }
        g_installArgument = 0;
        g_local = nullptr;
        g_sent.clear();
        (local.player->toggleRolePlay)();                         // nobody is the local player (no scene): nothing
        CHECK(g_sent.empty());
        destroy(other);
        destroy(local);
    }

    void testBiographyAndBadgeRequests()
    {
        std::printf("-- requestBiography / requestBadges\n");
        bindHooks();
        Ghost local = makeGhost(5100, 5101, true);
        Ghost other = makeGhost(5110, 5111, true);
        Ghost lonely = makeGhost(5120, 5121, false);        // a PlayerObject in no container
        CHECK(ContainerInterface::getContainedByObject(*local.player) == local.creature);

        // the local player asks once; the target is the creature that holds the ghost, no parameters
        g_local = local.player;
        local.player->requestBiography();
        CHECK_EQ(g_sent.size(), static_cast<size_t>(1));
        if (g_sent.size() == 1)
        {
            CHECK_EQ(g_sent[0].crc, crcOf("requestBiography"));
            CHECK_EQ(g_sent[0].target, 5100);
            CHECK(g_sent[0].params.empty());
        }
        local.player->requestBiography();
        local.player->requestBiography();
        CHECK_EQ(g_sent.size(), static_cast<size_t>(1));

        // anybody else's object asks every time
        g_sent.clear();
        other.player->requestBiography();
        other.player->requestBiography();
        CHECK_EQ(g_sent.size(), static_cast<size_t>(2));
        if (g_sent.size() == 2)
            CHECK(g_sent[0].target == 5110 && g_sent[1].target == 5110 && g_sent[0].crc == crcOf("requestBiography"));

        // the badges: every call, for any player, with the holding creature as the target
        g_sent.clear();
        local.player->requestBadges();
        local.player->requestBadges();
        other.player->requestBadges();
        CHECK_EQ(g_sent.size(), static_cast<size_t>(3));
        if (g_sent.size() == 3)
        {
            CHECK(g_sent[0].crc == crcOf("requestBadges") && g_sent[0].target == 5100 && g_sent[0].params.empty());
            CHECK(g_sent[1].target == 5100 && g_sent[2].target == 5110);
        }

        // no holding creature: nothing is sent; the local player's byte +0x410 is set anyway (the store comes before the lookup), so attaching the ghost later does
        // not make it ask
        g_sent.clear();
        g_local = lonely.player;
        CHECK(ContainerInterface::getContainedByObject(*lonely.player) == nullptr);
        lonely.player->requestBiography();
        lonely.player->requestBadges();
        CHECK(g_sent.empty());
        {
            std::vector<SlotId> slots;
            slots.push_back(SlotIdManager::findSlotId("ghost"));
            lonely.creature->addProperty(*new SlottedContainer(*lonely.creature, slots));
            SlottedContainmentProperty *const containment = new SlottedContainmentProperty(*lonely.player);
            lonely.player->addProperty(*containment);
            SlottedContainmentProperty::SlotArrangement arrangement;
            arrangement.push_back(SlotIdManager::findSlotId("ghost"));
            containment->addArrangement(arrangement);
            Container::ContainerErrorCode error = Container::CEC_Success;
            SlottedContainer *const container = static_cast<SlottedContainer *>(lonely.creature->getSlottedContainerProperty());
            CHECK(container->add(*lonely.player, 0, error));
        }
        CHECK(ContainerInterface::getContainedByObject(*lonely.player) == lonely.creature);
        lonely.player->requestBiography();
        CHECK(g_sent.empty());                                   // already marked as asked
        lonely.player->requestBadges();
        CHECK_EQ(g_sent.size(), static_cast<size_t>(1));

        // the retrieved flag is independent of the asked byte
        CHECK(!local.player->isBiographyRetrieved());
        local.player->setBiographyRetrieved(true);
        CHECK(local.player->isBiographyRetrieved() && !other.player->isBiographyRetrieved());
        g_local = nullptr;
        destroy(lonely);
        destroy(other);
        destroy(local);
    }

    void testTitleAndLanguages()
    {
        std::printf("-- setTitle, setSpokenLanguage, speaksLanguage, comprehendsLanguage\n");
        bindHooks();
        Ghost g = makeGhost(5200, 5201, true);
        Ghost other = makeGhost(5210, 5211, true);
        g_local = g.player;
        g_playerCreature = g.creature;
        PlayerObject &p = *g.player;

        // the title: nothing for the current title (initially empty), the command for any other
        p.setTitle("");
        CHECK(g_sent.empty());
        p.setTitle("combat_marksman_novice");
        CHECK_EQ(g_sent.size(), static_cast<size_t>(1));
        if (g_sent.size() == 1)
        {
            CHECK_EQ(g_sent[0].crc, crcOf("setCurrentSkillTitle"));
            CHECK_EQ(g_sent[0].target, 0);
            CHECK(g_sent[0].params == "combat_marksman_novice");
        }
        setTitle(p, "combat_marksman_novice");
        g_sent.clear();
        p.setTitle("combat_marksman_novice");
        CHECK(g_sent.empty());
        p.setTitle("combat_marksman_master");
        CHECK_EQ(g_sent.size(), static_cast<size_t>(1));
        g_sent.clear();

        // the spoken language: the table has basic 1, shyriiwook 2, huttese 3.  Current language 0: (0 == 0) is 1, so the id 1 is "unchanged" (the instruction sequence of
        // the original), every other valid id is sent as its number
        CHECK(GameLanguageManager::isLanguageValid(1) && GameLanguageManager::isLanguageValid(3) && !GameLanguageManager::isLanguageValid(0) && !GameLanguageManager::isLanguageValid(4));
        CHECK_EQ(p.getSpokenLanguage(), 0);
        p.setSpokenLanguage(1);
        CHECK(g_sent.empty());
        p.setSpokenLanguage(2);
        CHECK_EQ(g_sent.size(), static_cast<size_t>(1));
        if (g_sent.size() == 1)
        {
            CHECK_EQ(g_sent[0].crc, crcOf("setSpokenLanguage"));
            CHECK_EQ(g_sent[0].target, 0);
            CHECK(g_sent[0].params == "2");
        }
        g_sent.clear();
        p.setSpokenLanguage(0);                                  // not a language
        p.setSpokenLanguage(4);
        p.setSpokenLanguage(-1);
        CHECK(g_sent.empty());
        // current language 3: (3 == 0) is 0, which differs from every valid id -- even the language already spoken is sent again
        setInt(p, ClientObject::PI_firstParentClientServerNp, 9, 3);
        CHECK_EQ(p.getSpokenLanguage(), 3);
        p.setSpokenLanguage(3);
        CHECK_EQ(g_sent.size(), static_cast<size_t>(1));
        if (g_sent.size() == 1)
            CHECK(g_sent[0].params == "3");
        p.setSpokenLanguage(1);
        CHECK_EQ(g_sent.size(), static_cast<size_t>(2));
        if (g_sent.size() == 2)
            CHECK(g_sent[1].params == "1");
        g_sent.clear();

        // the skill mods of the player creature: base + bonus above zero
        setSkillMod(*g.creature, "speak_basic", 5, 0, 1);
        setSkillMod(*g.creature, "speak_huttese", 0, 0, 2);
        setSkillMod(*g.creature, "speak_shyriiwook", -2, 3, 3);
        setSkillMod(*g.creature, "comp_basic", 0, 1, 4);
        setSkillMod(*g.creature, "comp_shyriiwook", 0, 0, 5);
        CHECK(p.speaksLanguage(1));
        CHECK(!p.speaksLanguage(3));                              // 0 + 0
        CHECK(p.speaksLanguage(2));                               // -2 + 3 = 1
        CHECK(!p.speaksLanguage(4) && !p.speaksLanguage(0));      // no such language: the name is empty, no mod
        CHECK(p.comprehendsLanguage(1));                          // 0 + 1
        CHECK(!p.comprehendsLanguage(3));                         // "comp_huttese" is absent and so is "language_all_comprehend"
        CHECK(!p.comprehendsLanguage(2));                         // "comp_shyriiwook" is present with 0: no fallback
        setSkillMod(*g.creature, "language_all_comprehend", 4, 0, 6);
        CHECK(p.comprehendsLanguage(3));                          // absent: the all-languages mod applies
        CHECK(!p.comprehendsLanguage(2));                         // present with 0: the fallback is NOT consulted
        CHECK(p.comprehendsLanguage(4));                          // even an unknown language id (its mod name is empty, so absent)
        // another player's object answers false although the local creature has the mods
        CHECK(!other.player->speaksLanguage(1) && !other.player->comprehendsLanguage(1));
        // no player creature at all
        g_playerCreature = nullptr;
        CHECK(!p.speaksLanguage(1) && !p.comprehendsLanguage(1));
        g_playerCreature = g.creature;
        g_local = nullptr;
        CHECK(!p.speaksLanguage(1));
        g_playerCreature = nullptr;
        destroy(other);
        destroy(g);
    }

    void testDraftSchematicsAndExperience()
    {
        std::printf("-- addDraftSchematic, removeDraftSchematic, setExperience, getExperience and the CreatureObject forwards\n");
        bindHooks();
        Ghost g = makeGhost(5300, 5301, true);
        Ghost bare = makeGhost(5310, 5311, false);                // a creature without a ghost
        g_playerCreature = g.creature;
        PlayerObject &p = *g.player;
        typedef std::pair<uint32_t, uint32_t> Pair;

        p.addDraftSchematic(1, 2);
        p.addDraftSchematic(3, 4);
        p.addDraftSchematic(1, 2);
        CHECK_EQ(p.getDraftSchematics().size(), static_cast<size_t>(3));
        p.removeDraftSchematic(1, 2);                              // the FIRST equal pair only
        CHECK_EQ(p.getDraftSchematics().size(), static_cast<size_t>(2));
        CHECK(p.getDraftSchematics()[0] == Pair(3, 4) && p.getDraftSchematics()[1] == Pair(1, 2));
        p.removeDraftSchematic(2, 1);                              // the pair is ordered: no match
        p.removeDraftSchematic(9, 9);
        CHECK_EQ(p.getDraftSchematics().size(), static_cast<size_t>(2));

        int value = 77;
        CHECK(!p.getExperience("combat_general", value));
        CHECK_EQ(value, 77);                                       // untouched when absent
        p.setExperience("combat_general", 100);
        CHECK(p.getExperience("combat_general", value));
        CHECK_EQ(value, 100);
        p.setExperience("combat_general", 250);
        CHECK(p.getExperience("combat_general", value));
        CHECK_EQ(value, 250);
        CHECK_EQ(p.getExperience().size(), static_cast<size_t>(1));

        // the creature forwards: the ghost's data, and the answers without a ghost
        g.creature->addDraftSchematic(7, 8);
        CHECK_EQ(g.creature->getDraftSchematics().size(), static_cast<size_t>(3));
        g.creature->removeDraftSchematic(7, 8);
        CHECK_EQ(g.creature->getDraftSchematics().size(), static_cast<size_t>(2));
        g.creature->setExperience("crafting_general", 5);
        value = 99;
        CHECK(g.creature->getExperience("crafting_general", value) && value == 5);
        CHECK(!g.creature->getExperience("nothing", value));
        g.creature->addCommand("jump");
        g.creature->addCommand("sit");
        CHECK(g.creature->hasCommand("sit") && g.creature->hasCommand("jump") && !g.creature->hasCommand("stand"));
        CHECK_EQ(g.creature->getCommands().size(), static_cast<size_t>(2));
        g.creature->removeCommand("jump");
        CHECK(!g.creature->hasCommand("jump") && g.creature->getCommands().size() == 1);
        CHECK(p.hasCommand("sit"));
        CHECK_EQ(g.creature->getExperimentationPoints(), 8);       // 0x3a8 is initialised to 8 by the constructor
        CHECK_EQ(g.creature->getCraftingStage(), 0);
        setInt(p, ClientObject::PI_firstParentClientServerNp, 2, 3);   // crafting stage (variable 2 of the np package)
        CHECK_EQ(g.creature->getCraftingStage(), 3);

        value = 5;
        CHECK(!bare.creature->getExperience("crafting_general", value));
        CHECK_EQ(value, 0);                                        // clears the result without a ghost
        CHECK(bare.creature->getDraftSchematics().empty() && bare.creature->getCommands().empty() && !bare.creature->hasCommand("sit"));
        bare.creature->addCommand("sit");                          // nothing happens
        bare.creature->setExperience("x", 1);
        bare.creature->addDraftSchematic(1, 1);
        CHECK(bare.creature->getCommands().empty() && bare.creature->getDraftSchematics().empty());
        CHECK_EQ(bare.creature->getExperimentationPoints(), 0);
        CHECK_EQ(bare.creature->getCraftingStage(), 0);
        // both empty answers are the same static object
        CHECK(&bare.creature->getCommands() == &bare.creature->getCommands());
        g_playerCreature = nullptr;
        destroy(bare);
        destroy(g);
    }

    struct DraftChangedListener : public MessageDispatch::Callback
    {
        DraftChangedListener() : count(0), last(0)
        {
            connect(*this, &DraftChangedListener::changed, static_cast<PlayerObject::Messages::DraftSchematicsChanged *>(nullptr));
        }
        void changed(const PlayerObject &p) { ++count; last = &p; }
        int count;
        const PlayerObject *last;
    };

    void appendInsertDelta(Archive::ByteStream &s, uint32_t a, uint32_t b, uint16_t index)
    {
        Archive::put(s, static_cast<uint32_t>(1));      // command count
        Archive::put(s, static_cast<uint32_t>(1));      // target baseline command count
        Archive::put(s, static_cast<uint8_t>(1));       // INSERT
        Archive::put(s, index);
        Archive::put(s, a);
        Archive::put(s, b);
    }

    void testDraftSchematicsChangedMessage()
    {
        std::printf("-- the onChanged callback of the draft schematic vector: installed by the constructor, removed by endBaselines\n");
        bindHooks();
        Ghost g = makeGhost(5400, 5401, true);
        DraftChangedListener listener;
        // the vector changes during the baselines: the message goes out, with the player object
        Archive::ByteStream s = header(4);
        appendInsertDelta(s, 10, 11, 0);
        g.player->applyDeltas(ClientObject::PI_firstParentClientServerNp, s);
        CHECK_EQ(g.player->getDraftSchematics().size(), static_cast<size_t>(1));
        CHECK_EQ(listener.count, 1);
        CHECK(listener.last == g.player);
        g.player->addDraftSchematic(12, 13);                      // any change calls the callback
        CHECK_EQ(listener.count, 2);
        g.player->removeDraftSchematic(12, 13);
        CHECK_EQ(listener.count, 3);

        g.player->endBaselines();
        const int before = listener.count;
        g.player->addDraftSchematic(14, 15);
        g.player->removeDraftSchematic(14, 15);
        CHECK_EQ(listener.count, before);                         // no message after the baselines
        CHECK_EQ(g.player->getDraftSchematics().size(), static_cast<size_t>(1));
        destroy(g);
    }

    void testMiscAccessors()
    {
        std::printf("-- force power, privilege, food / drink, played time, the chair id\n");
        bindHooks();
        Ghost g = makeGhost(5500, 5501, true);
        PlayerObject &p = *g.player;

        p.clientSetMaxForcePower(500);
        p.clientSetForcePower(120);
        CHECK_EQ(p.getMaxForcePower(), 500);
        CHECK_EQ(p.getForcePower(), 120);
        p.clientSetForcePower(120);
        CHECK_EQ(p.getForcePower(), 120);
        p.clientSetForcePower(-4);
        CHECK_EQ(p.getForcePower(), -4);

        for (int privilege = 0; privilege < 5; ++privilege)
        {
            setPrivilege(p, static_cast<uint8_t>(privilege));
            CHECK_EQ(p.isCustomerServiceRepresentative(), privilege == 1);
            CHECK_EQ(p.isDeveloper(), privilege == 2);
            CHECK_EQ(p.isNormalPlayer(), privilege == 0);
        }

        setInt(p, ClientObject::PI_firstParentClientServerNp, 10, 11);    // food, food max, drink, drink max
        setInt(p, ClientObject::PI_firstParentClientServerNp, 11, 22);
        setInt(p, ClientObject::PI_firstParentClientServerNp, 12, 33);
        setInt(p, ClientObject::PI_firstParentClientServerNp, 13, 44);
        CHECK(p.getFood() == 11 && p.getMaxFood() == 22 && p.getDrink() == 33 && p.getMaxDrink() == 44);
        setInt(p, ClientObject::PI_firstParentClientServerNp, 14, 55);    // meds, meds max
        setInt(p, ClientObject::PI_firstParentClientServerNp, 15, 66);
        CHECK(p.getMeds() == 55 && p.getMaxMeds() == 66);
        // the jedi state value is exactly 2, 4 or 8 (1 = force sensitive, 6 = 2 | 4 and 16 are not)
        const int jediStates[] = { 0, 1, 2, 3, 4, 6, 8, 12, 16, -2 };
        const bool jediExpected[] = { false, false, true, false, true, false, true, false, false, false };
        for (size_t k = 0; k < sizeof(jediStates) / sizeof(jediStates[0]); ++k)
        {
            setInt(p, ClientObject::PI_firstParentClientServerNp, 17, jediStates[k]);
            CHECK_EQ(p.getJediState(), jediStates[k]);
            CHECK_EQ(p.isJedi(), jediExpected[k]);
        }

        // ftol(float timer) + the variable (truncation towards zero, the low dword of the 64 bit result)
        CHECK_EQ(PlayerObject::playedSecondsOf(100, 0.0f), 100);
        CHECK_EQ(PlayerObject::playedSecondsOf(100, 59.99f), 159);
        CHECK_EQ(PlayerObject::playedSecondsOf(100, -0.5f), 100);
        CHECK_EQ(PlayerObject::playedSecondsOf(100, -3.9f), 97);
        CHECK_EQ(PlayerObject::playedSecondsOf(-1, 2.0f), 1);
        Archive::ByteStream s = header(9);                               // played time (shared package variable 9, +0x554)
        Archive::put(s, static_cast<int32_t>(4000));
        p.applyDeltas(ClientObject::PI_shared, s);
        CHECK_EQ(p.getPlayedTime(), 4000);
        CHECK_EQ(p.getPlayedSeconds(), 4000);                            // the timer starts at 0
        p.alterPlayer(2.75f);                                            // the timer counts up
        CHECK_EQ(p.getPlayedSeconds(), 4002);
        p.alterPlayer(0.5f);
        CHECK_EQ(p.getPlayedSeconds(), 4003);                            // 3.25 -> 3
        s = header(9);
        Archive::put(s, static_cast<int32_t>(4010));                     // the server's update restarts the timer
        p.applyDeltas(ClientObject::PI_shared, s);
        p.alterPlayer(0.25f);
        CHECK_EQ(p.getPlayedSeconds(), 4010);

        CHECK_EQ(p.getLastSitOnAttemptUniqueId(), 0u);
        p.setLastSitOnAttemptUniqueId(0xdeadbeefu);
        CHECK_EQ(p.getLastSitOnAttemptUniqueId(), 0xdeadbeefu);
        destroy(g);
    }

    void testQuests()
    {
        std::printf("-- the quest queries\n");
        bindHooks();
        Ghost g = makeGhost(5600, 5601, true);
        PlayerObject &p = *g.player;
        CHECK_EQ(p.questCount(), 0);
        CHECK(!p.isQuestActive(0) && !p.isQuestComplete(0));

        setBitArray(p, 5, std::vector<uint8_t>({ 0x05, 0x80 }));        // active: bits 0, 2, 15
        setBitArray(p, 4, std::vector<uint8_t>({ 0x02 }));              // completed: bit 1
        CHECK(p.isQuestActive(0) && !p.isQuestActive(1) && p.isQuestActive(2) && p.isQuestActive(15) && !p.isQuestActive(16) && !p.isQuestActive(1000));
        CHECK(!p.isQuestComplete(0) && p.isQuestComplete(1) && !p.isQuestComplete(2) && !p.isQuestComplete(8));
        CHECK_EQ(p.questCount(), 3);                                    // the set bits of the active array + the map size (0)

        std::vector<QuestEntry> entries;
        const QuestEntry a = { 0x1000, 0, 0x0005, 0x0001 };             // in progress: tasks 0 and 2 active, task 0 done
        const QuestEntry b = { 0x2000, 1, 0x0000, 0x0000 };             // flagged (finished)
        const QuestEntry c = { 0x3000, 0, 0x0000, 0x8000 };             // in progress: no active task, task 15 done
        entries.push_back(a);
        entries.push_back(b);
        entries.push_back(c);
        setQuests(p, entries);
        CHECK_EQ(p.getQuests().size(), static_cast<size_t>(3));
        CHECK_EQ(p.questCount(), 6);

        CHECK(p.questHasActiveQuest(0x1000) && !p.questHasActiveQuest(0x2000) && p.questHasActiveQuest(0x3000) && !p.questHasActiveQuest(0x4000));

        CHECK(p.questHasActiveQuestTask(0x1000, 0) && !p.questHasActiveQuestTask(0x1000, 1) && p.questHasActiveQuestTask(0x1000, 2) && !p.questHasActiveQuestTask(0x1000, 3));
        CHECK(p.questHasActiveQuestTask(0x1000, 32));                   // 1 << (32 & 31) = bit 0
        CHECK(p.questHasActiveQuestTask(0x1000, 258));                  // the byte 2
        CHECK(!p.questHasActiveQuestTask(0x1000, 16));                  // bit 16 is outside the 16 bit mask
        CHECK(!p.questHasActiveQuestTask(0x2000, 0));                   // a flagged entry has no active task
        CHECK(!p.questHasActiveQuestTask(0x3000, 0));
        CHECK(!p.questHasActiveQuestTask(0x4000, 0));

        CHECK(p.questHasCompletedQuestTask(0x1000, 0) && !p.questHasCompletedQuestTask(0x1000, 1));
        CHECK(p.questHasCompletedQuestTask(0x2000, 7) && p.questHasCompletedQuestTask(0x2000, 31));   // a flagged entry counts every task as done
        CHECK(p.questHasCompletedQuestTask(0x3000, 15) && !p.questHasCompletedQuestTask(0x3000, 14));
        CHECK(!p.questHasCompletedQuestTask(0x4000, 0));

        // the quest lists look every key up in the QuestManager; the manager knows none of these quests: nothing is appended
        std::vector<const Quest *> quests;
        p.questGetAllQuests(quests);
        p.questGetActiveQuests(quests);
        CHECK(quests.empty());
        destroy(g);
    }
    void testTopmostContainer()
    {
        std::printf("-- ContainerInterface::getTopmostContainer (the forwarder)\n");
        bindHooks();
        Ghost inner = makeGhost(5700, 5701, true);                        // the player in the ghost slot of creature 5700
        Ghost outer = makeGhost(5710, 5711, true);
        CHECK(ContainerInterface::getTopmostContainer(nullptr, false) == nullptr);
        CHECK(ContainerInterface::getTopmostContainer(nullptr, true) == nullptr);
        CHECK(ContainerInterface::getTopmostContainer(inner.creature, false) == inner.creature);       // nothing contains the creature
        CHECK(ContainerInterface::getTopmostContainer(inner.player, false) == inner.creature);         // one level
        CHECK(ContainerInterface::getTopmostContainer(inner.player, true) == inner.creature);          // no cell: the same
        // creature 5700 is held by creature 5710 (a second level)
        inner.creature->getContainedByProperty()->setContainedBy(NetworkId(5710));
        CHECK(ContainerInterface::getContainedByObject(*inner.creature) == outer.creature);
        CHECK(ContainerInterface::getTopmostContainer(inner.player, false) == outer.creature);
        CHECK(ContainerInterface::getTopmostContainer(inner.creature, false) == outer.creature);
        CHECK(ContainerInterface::getTopmostContainer(outer.creature, false) == outer.creature);
        CHECK(ContainerInterface::getTopmostContainer(inner.player, true) == outer.creature);
        inner.creature->getContainedByProperty()->setContainedBy(NetworkId::cms_invalid);
        CHECK(ContainerInterface::getTopmostContainer(inner.player, false) == inner.creature);
        destroy(outer);
        destroy(inner);
    }
}

int main()
{
    std::setvbuf(stdout, 0, _IONBF, 0);
    try
    {
        setUpEnvironment();
        FoundationDebug::setReportSink([](int, const char *) {});
        testPackageIndexes();
        testFlags();
        testToggles();
        testBiographyAndBadgeRequests();
        testTitleAndLanguages();
        testDraftSchematicsAndExperience();
        testDraftSchematicsChangedMessage();
        testMiscAccessors();
        testQuests();
        testTopmostContainer();
    }
    catch (const std::exception &e)
    {
        std::printf("EXCEPTION %s\n", e.what());
        return 2;
    }
    std::printf("w20_03_player_profile_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
