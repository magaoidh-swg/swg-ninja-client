// swgcui_character_unit_test -- behaviour of the character sheet / skills / experience monitor screens with hand-derived expectations.
// The screens run on pages built from text with stand-ins for the widgets other libraries own (tests/swgCuiCharacter/CharTestSupport.h), string tables
// held in memory (so a wrong StringId shows up as a wrong text) and a recording SwgCuiCharacterHost / CuiManagersHost.  No client install needed.
#include "NmTestSupport.h"       // tests/cuiNetworkManagers: CHECK(cond, fmt, ...), nm::TestHost, in-memory string tables

#include "CharTestSupport.h"
#include "CharGraphPages.h"

#include "PerThreadData.h"

#include "Callback.h"
#include "DataTableManager.h"
#include "IffSource.h"
#include "LocalMachineOptionManager.h"
#include "Emitter.h"
#include "CuiDeleteSkillConfirmation.h"
#include "CuiManager.h"
#include "CuiMessageBox.h"
#include "CuiSkillManager.h"
#include "GameMessages.h"
#include "Message.h"
#include "SwgCuiCharacterMessages.h"
#include "SwgCuiCharacterSetup.h"
#include "SwgCuiCharacterSheet.h"
#include "SwgCuiCharacterStringIds.h"
#include "SwgCuiCharacterUtil.h"
#include "SwgCuiExpMonitor.h"
#include "SwgCuiExpMonitorBox.h"
#include "SwgCuiSkills2.h"
#include "UIDataSource.h"
#include "UIData.h"
#include "SwgCuiSkills2MyStats.h"
#include "SwgCuiSkills2Profession.h"
#include "SwgCuiSkills2ProfessionGraph.h"
#include "SwgCuiSkills2ProfessionList.h"
#include "SkillManager.h"
#include "SkillObject.h"
#include "SyntheticTables.h"
#include "Transceiver.h"
#include "UIImage.h"
#include "UIManager.h"
#include "UITabbedPane.h"

#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>

using namespace CharTest;
using CharTest::UiN;
using CharTest::UiW;
using nm::W;
using nm::N;

namespace
{
    typedef Unicode::String UStr;

    std::string text(const UIText *t) { return nm::N(t->GetLocalText()); }
    std::string textOf(UIText *t) { return nm::N(UStr(t->GetLocalText().begin(), t->GetLocalText().end())); }

    // ---- the string tables every test shares: "<table>:<name>" texts so that a wrong id shows --------------------------------------------------------------------------
    std::map<std::string, std::map<std::string, std::string> > tables()
    {
        std::map<std::string, std::map<std::string, std::string> > t;
        const char *const charsheet[] = { "homeless", "married", "unmarried", "unknown", "faction_neutral", "faction_rebelcovert", "faction_rebeldeclared", "faction_rebelonleave",
            "faction_imperialcovert", "faction_imperialdeclared", "faction_imperialonleave", "statmig_usealltpoints", "badges_earned", "badges_unearned", "badges_none", "badges_all" };
        for (size_t i = 0; i < sizeof(charsheet) / sizeof(charsheet[0]); ++i)
            t["ui_charsheet"][charsheet[i]] = std::string("cs.") + charsheet[i];
        t["planet_n"]["corellia"] = "Corellia";
        t["planet_n"]["tatooine"] = "Tatooine";
        t["faction/faction_names"]["rebel"] = "Rebel Alliance";
        t["faction/faction_names"]["imperial"] = "Galactic Empire";
        t["ui"]["skill_delete_you_requested"] = "You asked to surrender. ";
        t["ui"]["skill_delete_skill"] = "Skill: ";
        t["ui"]["skill_delete_confirm"] = "Type YES to confirm.";
        t["ui"]["skill_delete_incorrect_text"] = "Incorrect. ";
        t["ui"]["skill_delete_you_entered"] = "You entered: ";
        t["ui"]["skill_delete_required_yes"] = "YES is required.";
        t["skl_n"]["alpha"] = "Alpha Skill";
        t["skl_n"]["beta"] = "Beta Skill";
        t["skl_n"]["gamma"] = "Gamma Skill";
        t["exp_n"]["combat"] = "Combat";
        t["exp_d"]["combat"] = "Combat experience";
        t["stat_n"]["agility"] = "Agility";
        t["stat_d"]["agility"] = "Agility description";
        t["stat_n"]["private_x"] = "Hidden";
        t["cmd_n"]["cert_alpha"] = "Certified alpha";
        return t;
    }

    // ---- the page of the character sheet ----------------------------------------------------------------------------------------------------------------------------------
    const char *const kSheetDoc =
        "<Page Name='top' Size='400,300'><Page Name='sheet' Size='400,300'>"
        "<Data Name='CodeData' buttonStatMigration='buttonStatMigration' tabs='tabs' tableFactions='tableFactions' forcePowerBar='pageParent.forcePowerBar' forcePowerText='forcePowerText'"
        " pageAttributes='pageAttributes' pageFactions='pageFactions' textCharacterName='textCharacterName' rank='rank' textShockWounds='textShockWounds' imageFoodBar='imageFoodBar'"
        " imageFoodBarBack='imageFoodBarBack' imageDrinkBar='imageDrinkBar' imageDrinkBarBack='imageDrinkBarBack' textPvp='textPvp' factionRebelText='factionRebelText'"
        " factionImperialText='factionImperialText' title='title' bornDate='bornDate' species='species' home='home' playedTime='playedTime' married='married' bio='bio' badges='badges'"
        " bankLocation='bankLocation' bindLocation='bindLocation' lotsAvailable='lotsAvailable' guild='guild' guildAbbreviation='guildAbbreviation'/>"
        "<Button Name='buttonStatMigration'/><TabbedPane Name='tabs'/><Table Name='tableFactions'/>"
        "<Page Name='pageParent' Size='100,10'><Image Name='forcePowerBar' Size='0,10'/></Page>"
        "<Text Name='forcePowerText'/><Page Name='pageAttributes'/><Page Name='pageFactions'/>"
        "<Text Name='textCharacterName'/><Text Name='rank'/><Text Name='textShockWounds'/>"
        "<Image Name='imageFoodBar'/><Image Name='imageFoodBarBack' Size='200,10'/><Image Name='imageDrinkBar'/><Image Name='imageDrinkBarBack' Size='80,10'/>"
        "<Text Name='textPvp'/><Text Name='factionRebelText'/><Text Name='factionImperialText'/><Text Name='title'/><Text Name='bornDate'/><Text Name='species'/>"
        "<Text Name='home'/><Text Name='playedTime'/><Text Name='married'/><Text Name='bio'/><Text Name='badges'/><Text Name='bankLocation'/><Text Name='bindLocation'/>"
        "<Text Name='lotsAvailable'/><Text Name='guild'/><Text Name='guildAbbreviation'/>"
        "</Page></Page>";

    template <class T> T *child(UIPage &page, const char *name) { return dynamic_cast<T *>(page.GetObjectFromPath(name)); }

    // a payload message as the Receiver hands it over
    template <class M> MessageDispatch::Message<Archive::ByteStream> *payload(const char *name, const M &m)
    {
        return new MessageDispatch::Message<Archive::ByteStream>(name, m.pack());
    }

    struct Feed
    {
        SwgCuiCharacterSheet &sheet;
        MessageDispatch::Emitter &emitter;
        void bytes(const char *name, const Archive::ByteStream &b) const
        {
            MessageDispatch::Message<Archive::ByteStream> message(name, b);
            sheet.getReceiver().receiveMessage(emitter, message);
        }
        template <class M> void operator()(const char *name, const M &m) const { bytes(name, m.pack()); }
    };

    // ---------------------------------------------------------------------------------------------------------------------------------------------------------------
    void testStringIds()
    {
        std::printf("-- StringIds\n");
        nm::installLocalization(tables());
        unsigned count = 0;
        const SwgCuiCharacterStringIds::Entry *const e = SwgCuiCharacterStringIds::entries(count);
        CHECK(count == 22, "22 ids");
        CHECK(std::string(e[0].text) == "skill_delete_you_requested" && std::string(e[0].table) == "ui" && SwgCuiCharacterStringIds::skill_delete_you_requested().getText() == "skill_delete_you_requested",
              "first id");
        CHECK(SwgCuiCharacterStringIds::charsheet_badges_all().getTable() == "ui_charsheet" && SwgCuiCharacterStringIds::charsheet_badges_all().localize() == W("cs.badges_all"), "ui_charsheet ids localize");
        CHECK(SwgCuiCharacterStringIds::skill_delete_confirm().localize() == W("Type YES to confirm."), "ui ids localize");
    }

    void testUtil()
    {
        std::printf("-- x87 helpers\n");
        // fild 3; fidiv 4; (0.75) fimul 100 = 75 exactly
        CHECK(SwgCuiCharacterUtil::ftolDivMul(3, 4, 100) == 75, "3/4*100");
        // 1/3 * 3: at 53 bits 0.333..33 * 3 = 1.0 (rounds up to exactly one) -> 1; at 24 bits 0.33333334 * 3 = 1.0000000298 rounds to 1.0 -> 1
        CHECK(SwgCuiCharacterUtil::ftolDivMul(1, 3, 3) == 1, "1/3*3");
        CHECK(SwgCuiCharacterUtil::ftolDivMul(7, 3, 9) == 21, "7/3*9");
        CHECK(SwgCuiCharacterUtil::ftolFractionOfWidth(50, 100, 200) == 100, "half of 200");
        CHECK(SwgCuiCharacterUtil::ftolFractionOfWidth(150, 100, 200) == 200, "clamped to one");
        CHECK(SwgCuiCharacterUtil::ftolFractionOfWidth(-5, 100, 200) == 0, "clamped to zero");
        volatile int zero = 0;
        CHECK(SwgCuiCharacterUtil::ftolFractionOfWidth(5, zero, 200) == 200, "+inf is clamped to one");
        CHECK(SwgCuiCharacterUtil::ftolFractionOfWidth(zero, zero, 200) == 0, "0/0 is a NaN: the 64 bit fistp stores 0x8000000000000000 whose low dword is 0");
        CHECK(SwgCuiCharacterUtil::ftolTruncate(4294967296.0 + 5.0) == 5 && SwgCuiCharacterUtil::ftolTruncate(-2.9) == -2 && SwgCuiCharacterUtil::ftolTruncate(2147483648.0) == static_cast<int>(0x80000000u), "__ftol keeps the low dword of the 64 bit result");
        CHECK(SwgCuiCharacterUtil::ftolFractionOfWidth(1, 3, 90) == 30 || SwgCuiCharacterUtil::ftolFractionOfWidth(1, 3, 90) == 29, "a third of 90 (30 at 53 bits, 30 at 24 bits)");
        CHECK(SwgCuiCharacterUtil::formatInt("%+d", 5) == W("+5") && SwgCuiCharacterUtil::formatInt("%+d/%+d", 5, 3) == W("+5/+3") && SwgCuiCharacterUtil::formatInt("%d", -4) == W("-4"), "number formats");
    }

    void testDeleteSkillConfirmation()
    {
        std::printf("-- CuiDeleteSkillConfirmation\n");
        nm::installLocalization(tables());
        nm::TestHost host;
        CuiManagersHost::setHost(&host);
        UIPage *page = loadPage("<Page Name='top'><Page Name='confirm'><Data Name='CodeData' buttonOk='ok' buttonCancel='cancel' textBox='box' textInstructions='instr'/>"
                                "<Button Name='ok'/><Button Name='cancel'/><Textbox Name='box'/><Text Name='instr'/></Page></Page>", "confirm");
        CHECK(page != nullptr, "page loads");
        if (!page)
            return;
        CuiDeleteSkillConfirmation *c = new CuiDeleteSkillConfirmation(*page);
        c->fetch();
        c->setSkill("alpha");
        CHECK(c->getSkill() == "alpha", "skill remembered");
        // "ui:skill_delete_you_requested" + "ui:skill_delete_skill" + the localized skill name + "\n\n" + "ui:skill_delete_confirm"
        CHECK(textOf(c->getTextInstructions()) == "You asked to surrender. Skill: Alpha Skill\n\nType YES to confirm.", "instructions: [%s]", textOf(c->getTextInstructions()).c_str());

        struct Sink
        {
            MessageDispatch::Callback callback;
            std::vector<std::string> got;
            Sink() { callback.connect(*this, &Sink::on, static_cast<CuiDeleteSkillConfirmation::Message::DeleteSkillConfirmation *>(nullptr)); }
            void on(const std::string &s) { got.push_back(s); }
        } sink;

        const char *const accepted[] = { "y", "Y", "ye", "YE", "yes", "Yes", "YES" };
        for (size_t i = 0; i < sizeof(accepted) / sizeof(accepted[0]); ++i)
        {
            c->getTextBox()->SetLocalText(W(accepted[i]));
            c->activate(nullptr);
            c->confirm();
            CHECK(sink.got.size() == i + 1 && sink.got.back() == "alpha", "\"%s\" confirms", accepted[i]);
            CHECK(!c->isActive(), "the page closes after \"%s\"", accepted[i]);
        }
        const size_t before = sink.got.size();
        const char *const refused[] = { "", "n", "yess", "yes ", "no", "eyes" };
        for (size_t i = 0; i < sizeof(refused) / sizeof(refused[0]); ++i)
        {
            c->getTextBox()->SetLocalText(W(refused[i]));
            c->confirm();
        }
        CHECK(sink.got.size() == before, "nothing else is emitted");
        // the button pair
        c->getTextBox()->SetLocalText(W("yes"));
        c->activate(nullptr);
        c->OnButtonPressed(c->getButtonCancel());
        CHECK(!c->isActive() && sink.got.size() == before, "cancel closes without a message");
        c->activate(nullptr);
        c->OnButtonPressed(c->getButtonOk());
        CHECK(sink.got.size() == before + 1, "ok confirms");
        c->release();
        CuiManagersHost::setHost(nullptr);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------------------
    void testCharacterSheet()
    {
        std::printf("-- SwgCuiCharacterSheet\n");
        nm::installLocalization(tables());
        nm::TestHost game;
        game.player = true;
        game.playerCreature = true;
        game.playerId = NetworkId(static_cast<int64_t>(777));
        CuiManagersHost::setHost(&game);
        TestHost host;
        SwgCuiCharacterHost::setHost(&host);
        SwgCuiCharacterSheet::resetEnabledTimerForTest();

        UIPage *page = loadPage(kSheetDoc, "sheet");
        CHECK(page != nullptr, "sheet page loads");
        if (!page)
            return;
        SwgCuiCharacterSheet *sheet = new SwgCuiCharacterSheet(*page);
        sheet->fetch();
        static_cast<TestTable *>(sheet->getTableFactions())->model = makeModel();

        // ---- after the constructor -------------------------------------------------------------------------------------------------------------------------------
        CHECK(textOf(sheet->getTextBankLocation()) == "cs.unknown" && textOf(sheet->getTextBindLocation()) == "cs.unknown" && textOf(sheet->getTextLotsAvailable()) == "cs.unknown",
              "bank / bind / lots start as 'unknown'");
        CHECK(textOf(sheet->getTextCharacterName()).empty() && textOf(sheet->getTextRank()).empty() && textOf(sheet->getTextShockWounds()).empty(), "name, rank and wounds start empty");
        CHECK(!sheet->isIconifiable() && sheet->isCloseable() && sheet->isCloseDeactivates(), "states: closeable, closeDeactivates, not iconifiable");
        CHECK(sheet->getImageFoodBar()->GetWidth() == 0, "the food bar starts empty");
        CHECK((sheet->getTextBadges()->GetFlags() & UIText::F_PreLocalized) != 0 && (sheet->getTextForcePower()->GetFlags() & UIText::F_PreLocalized) != 0, "badges and force power are pre-localized");
        CHECK((sheet->getTextBio()->GetFlags() & UIText::F_Editable) == 0, "bio is not editable");
        CHECK(!sheet->getForcePowerBar()->IsVisible(), "the force bar is hidden");
        CHECK(sheet->getTableFactions() != nullptr, "table");

        // ---- activation -------------------------------------------------------------------------------------------------------------------------------------------------
        host.creature.name = W("Luke");
        host.creature.networkId = NetworkId(static_cast<int64_t>(777));
        host.creature.hasSpecies = true;
        host.creature.speciesName = W("Human");
        host.creature.rankName = W("Master");
        host.creature.shockWounds = 12;
        host.ghostInfo.birthDate = 1234;
        host.ghostInfo.playedTime = 56789;
        host.ghostInfo.food = 50;
        host.ghostInfo.foodMax = 200;
        host.ghostInfo.drink = 20;
        host.ghostInfo.drinkMax = 40;
        host.ghostInfo.forcePower = 30;
        host.ghostInfo.maxForcePower = 100;
        host.ghostInfo.biographyRetrieved = false;
        game.offline = false;
        sheet->activate(nullptr);
        CHECK(sheet->isActive(), "active");
        CHECK(textOf(sheet->getTextCharacterName()) == "Luke" && textOf(sheet->getTextRank()) == "Master", "name and rank");
        CHECK(textOf(sheet->getTextSpecies()) == "Human", "species");
        CHECK(textOf(sheet->getTextBornDate()) == "1234" && textOf(sheet->getTextPlayedTime()) == "56789", "born date and played time are plain numbers");
        CHECK(textOf(sheet->getTextShockWounds()) == "12", "shock wounds");
        CHECK(textOf(sheet->getTextHome()) == "cs.homeless" && textOf(sheet->getTextMarried()) == "cs.unmarried", "home and spouse defaults");
        CHECK(host.log.size() >= 2 && host.log[0] == "requestBiography" && host.log[1] == "requestBadges", "biography then badges are requested");
        // the requests: faction (on activation), then stomach, money, guild, and the command
        CHECK(game.sent.size() == 4, "four messages sent: %d", static_cast<int>(game.sent.size()));
        if (game.sent.size() == 4)
        {
            CHECK(game.sent[0].type == GameNetworkMessage::calculateType("FactionRequestMessage") && game.sent[0].reliable, "FactionRequestMessage first");
            CHECK(game.sent[1].type == GameNetworkMessage::calculateType("StomachRequestMessage"), "StomachRequestMessage");
            CHECK(game.sent[2].type == GameNetworkMessage::calculateType("PlayerMoneyRequest"), "PlayerMoneyRequest");
            CHECK(game.sent[3].type == GameNetworkMessage::calculateType("GuildRequestMessage"), "GuildRequestMessage");
        }
        CHECK(game.commands.size() == 1 && game.commands[0].byName && game.commands[0].name == "requestCharacterSheetInfo" && game.commands[0].target == 0 && game.commands[0].params.empty(),
              "the character sheet command");
        // bars: width 200 * 50/200 = 50 and 80 * 20/40 = 40; force 30/100 of the parent (100) = 30
        CHECK(sheet->getImageFoodBar()->GetWidth() == 50, "food bar %d", sheet->getImageFoodBar()->GetWidth());
        CHECK(sheet->getImageDrinkBar()->GetWidth() == 40, "drink bar %d", sheet->getImageDrinkBar()->GetWidth());
        CHECK(sheet->getForcePowerBar()->IsVisible() && textOf(sheet->getTextForcePower()) == "30/100", "force text [%s]", textOf(sheet->getTextForcePower()).c_str());
        CHECK(sheet->getForcePowerBar()->GetWidth() == 30, "force bar width %d", sheet->getForcePowerBar()->GetWidth());
        // the page is hidden until the timer has run out (not offline)
        CHECK(!SwgCuiCharacterSheet::isShowEnabled() && !page->IsVisible(), "hidden while the enable timer runs");
        sheet->update(1.0f);
        CHECK(!SwgCuiCharacterSheet::isShowEnabled(), "one second is not enough");
        sheet->update(1.0f);
        CHECK(SwgCuiCharacterSheet::isShowEnabled() && page->IsVisible(), "two seconds shows the page");

        // ---- biography ----------------------------------------------------------------------------------------------------------------------------------------------------
        host.ghostInfo.biography = W("A farm boy.");
        game.isPlayerObjectFlag = true;
        static char fakeGhostStorage[16];
        SwgCuiCharacterMessages::emitBiographyRetrieved(SwgCuiCharacterMessages::BiographyPayload(host.creature.networkId, reinterpret_cast<const PlayerObject *>(fakeGhostStorage)));
        CHECK(textOf(sheet->getTextBio()) == "A farm boy.", "biography arrives");
        game.isPlayerObjectFlag = false;
        host.ghostInfo.biography = W("Other");
        SwgCuiCharacterMessages::emitBiographyRetrieved(SwgCuiCharacterMessages::BiographyPayload(host.creature.networkId, reinterpret_cast<const PlayerObject *>(fakeGhostStorage)));
        CHECK(textOf(sheet->getTextBio()) == "A farm boy.", "another player's biography is ignored");
        game.isPlayerObjectFlag = true;

        MessageDispatch::Emitter *const noEmitter = nullptr;
        (void)noEmitter;

        // ---- the messages ------------------------------------------------------------------------------------------------------------------------------------------------------
        MessageDispatch::Emitter emitter;
        Feed feed = { *sheet, emitter };

        // FactionResponseMessage: standing texts and the table (names lower-cased, the float values truncated)
        {
            std::vector<std::string> names;
            names.push_back("REBEL");
            names.push_back("imperial");
            std::vector<float> values;
            values.push_back(1500.9f);
            values.push_back(-20.5f);
            feed("FactionResponseMessage", FactionResponseMessage("rebel", 11, 22, 33, names, values));
            CHECK(textOf(sheet->getTextFactionRebel()) == "11" && textOf(sheet->getTextFactionImperial()) == "22", "standing texts");
            CHECK(sheet->getFactions().size() == 2 && sheet->getFactions().at("REBEL") == 1500 && sheet->getFactions().at("imperial") == -20, "values truncate toward zero");
            UITableModelDefault *const model = static_cast<TestTable *>(sheet->getTableFactions())->model;
            CHECK(model != nullptr && model->GetRowCount() == 2, "the table has two rows");
            if (model && model->GetRowCount() == 2)
            {
                // map order of the original keys ("REBEL" < "imperial"), the cell text is the localized lower-cased name and "%d" of the value
                UIString a, b, c, d;
                model->GetValueAtText(0, 0, a);
                model->GetValueAtText(0, 1, b);
                model->GetValueAtText(1, 0, c);
                model->GetValueAtText(1, 1, d);
                CHECK(UiN(a) == "Rebel Alliance" && UiN(b) == "1500" && UiN(c) == "Galactic Empire" && UiN(d) == "-20", "faction rows [%s] [%s] [%s] [%s]", UiN(a).c_str(), UiN(b).c_str(), UiN(c).c_str(), UiN(d).c_str());
            }
        }
        // a count mismatch keeps the old map
        {
            std::vector<std::string> names(1, "rebel");
            std::vector<float> values;
            feed("FactionResponseMessage", FactionResponseMessage("rebel", 5, 6, 7, names, values));
            CHECK(sheet->getFactions().size() == 2 && textOf(sheet->getTextFactionRebel()) == "5", "a name / value count mismatch keeps the map but updates the standing");
        }
        // GuildResponseMessage for the player
        {
            feed("GuildResponseMessage", GuildResponseMessage(777, "Rogue Squadron", "RS"));
            CHECK(textOf(sheet->getTextCharacterName()) == "Luke <Rogue Squadron> [RS]", "guild name and abbreviation after the name: [%s]", textOf(sheet->getTextCharacterName()).c_str());
            CHECK(textOf(sheet->getTextGuild()) == "Rogue Squadron" && textOf(sheet->getTextTitle2()) == "RS", "guild texts (the abbreviation lands in the 'title' widget like the original)");
            feed("GuildResponseMessage", GuildResponseMessage(777, "Lone Wolves", ""));
            CHECK(textOf(sheet->getTextCharacterName()) == "Luke <Lone Wolves>", "no abbreviation, no brackets");
            feed("GuildResponseMessage", GuildResponseMessage(777, "", ""));
            CHECK(textOf(sheet->getTextCharacterName()) == "Luke", "no guild: the plain name");
            feed("GuildResponseMessage", GuildResponseMessage(5, "Other Guild", "OG"));
            CHECK(textOf(sheet->getTextGuild()).empty(), "a guild of somebody else is ignored");
        }
        // PlayerMoneyResponse: read and dropped
        feed("PlayerMoneyResponse", PlayerMoneyResponse(1, 2));
        // BadgesResponseMessage: earned list + unearned list
        {
            host.badgeNames[0] = "First Steps";
            host.badgeNames[33] = "Second Word";
            host.badgeDescriptions[1] = "Beat the game";
            host.badgeDescriptions[2] = "Hidden one";
            host.hiddenBadges.insert("Hidden one");
            std::vector<uint32_t> words(15, 0u);
            words[0] = 1u;            // bit 0
            words[1] = 2u;            // bit 33
            feed("BadgesResponseMessage", BadgesResponseMessage(777, words));
            const std::string badges = textOf(sheet->getTextBadges());
            // earned header, two names, unearned header (the inverted bits: 1 and 2 are unowned -> "Beat the game", "Hidden one" is filtered)
            const std::string expected = std::string("cs.badges_earned\n") + "\\#pcontrast1 x\\>025First Steps\\>000\\#.\n" + "\\#pcontrast1 x\\>025Second Word\\>000\\#.\n" +
                                         "cs.badges_unearned\n" + "\\>025Beat the game\\>000\n";
            CHECK(badges == expected, "badges text [%s]", badges.c_str());
            CHECK(sheet->getBadgeWords().size() == 15 && sheet->getBadgeWords()[1] == 2u, "words kept");
            // nothing earned, everything earned
            feed("BadgesResponseMessage", BadgesResponseMessage(777, std::vector<uint32_t>()));
            CHECK(textOf(sheet->getTextBadges()).find("cs.badges_earned\n\\>025cs.badges_none\\>000\n") == 0, "no badge: the 'none' line");
            // another player's badges
            const std::string before = textOf(sheet->getTextBadges());
            feed("BadgesResponseMessage", BadgesResponseMessage(5, words));
            CHECK(textOf(sheet->getTextBadges()) == before, "badges of somebody else are ignored");
            host.badgeDescriptions.clear();
            std::vector<uint32_t> all(15, 0xffffffffu);
            feed("BadgesResponseMessage", BadgesResponseMessage(777, all));
            CHECK(textOf(sheet->getTextBadges()).size() > 0 && textOf(sheet->getTextBadges()).find("cs.badges_unearned\n\\>025cs.badges_all\\>000\n") != std::string::npos, "all earned: the 'all' line");
        }
        // CharacterSheetResponseMessage (packed by hand: the message class has no value constructor)
        {
            struct Vec { float x, y, z; };
            auto pack = [](const Vec &bind, const char *bindPlanet, const char *bankPlanet, const Vec &home, const char *homePlanet, const char16_t *spouse, int lots, int factionCrc, int status)
            {
                Archive::ByteStream b;
                Archive::put(b, static_cast<uint16_t>(13));
                Archive::put(b, static_cast<uint32_t>(GameNetworkMessage::calculateType("CharacterSheetResponseMessage")));
                Archive::put(b, static_cast<int32_t>(0));
                Archive::put(b, static_cast<int32_t>(0));
                Archive::put(b, bind.x); Archive::put(b, bind.y); Archive::put(b, bind.z);
                Archive::put(b, std::string(bindPlanet));
                Archive::put(b, bind.x); Archive::put(b, bind.y); Archive::put(b, bind.z);      // the bank vector (unused by the sheet)
                Archive::put(b, std::string(bankPlanet));
                Archive::put(b, home.x); Archive::put(b, home.y); Archive::put(b, home.z);
                Archive::put(b, std::string(homePlanet));
                Archive::put(b, std::u16string(spouse));
                Archive::put(b, static_cast<int32_t>(lots));
                Archive::put(b, static_cast<int32_t>(factionCrc));
                Archive::put(b, static_cast<int32_t>(status));
                return b;
            };
            const Vec bind = { 1.5f, -2.0f, 3.25f };
            const Vec home = { 100.0f, 0.5f, -7.0f };
            feed.bytes("CharacterSheetResponseMessage", pack(bind, "corellia", "tatooine", home, "tatooine", u"Leia", 9, 0x16148850, 2));
            CHECK(textOf(sheet->getTextLotsAvailable()) == "9", "lots");
            CHECK(textOf(sheet->getTextBindLocation()) == "1.5,-2,3.25, Corellia", "bind: coordinates, planet: [%s]", textOf(sheet->getTextBindLocation()).c_str());
            CHECK(textOf(sheet->getTextBankLocation()) == "Tatooine", "bank: the planet only: [%s]", textOf(sheet->getTextBankLocation()).c_str());
            CHECK(textOf(sheet->getTextHome()) == "100,0.5,-7, Tatooine", "home");
            CHECK(textOf(sheet->getTextPvp()) == "cs.faction_rebeldeclared", "rebel status 2 is declared: [%s]", textOf(sheet->getTextPvp()).c_str());
            CHECK(textOf(sheet->getTextMarried()) == "Leia", "spouse");
            feed.bytes("CharacterSheetResponseMessage", pack(bind, "corellia", "tatooine", home, "tatooine", u"Leia", 9, 0x16148850, 0));
            CHECK(textOf(sheet->getTextPvp()) == "cs.faction_rebelonleave", "rebel status 0 is on leave");
            feed.bytes("CharacterSheetResponseMessage", pack(bind, "corellia", "tatooine", home, "tatooine", u"Leia", 9, 0x16148850, 1));
            CHECK(textOf(sheet->getTextPvp()) == "cs.faction_rebelcovert", "rebel status 1 is covert");
            feed.bytes("CharacterSheetResponseMessage", pack(bind, "corellia", "tatooine", home, "tatooine", u"", 0, static_cast<int>(0xdb4acc54u), 2));
            CHECK(textOf(sheet->getTextPvp()) == "cs.faction_imperialdeclared" && textOf(sheet->getTextMarried()) == "cs.unmarried" && textOf(sheet->getTextLotsAvailable()) == "0", "imperial declared, no spouse");
            feed.bytes("CharacterSheetResponseMessage", pack(bind, "corellia", "tatooine", home, "tatooine", u"", 0, static_cast<int>(0xdb4acc54u), 0));
            CHECK(textOf(sheet->getTextPvp()) == "cs.faction_imperialonleave", "imperial status 0");
            feed.bytes("CharacterSheetResponseMessage", pack(bind, "corellia", "tatooine", home, "tatooine", u"", 0, static_cast<int>(0xdb4acc54u), 1));
            CHECK(textOf(sheet->getTextPvp()) == "cs.faction_imperialcovert", "imperial status 1");
            feed.bytes("CharacterSheetResponseMessage", pack(bind, "corellia", "tatooine", home, "tatooine", u"", 0, 0, 7));
            CHECK(textOf(sheet->getTextPvp()) == "cs.faction_neutral", "no faction crc: neutral");
            feed.bytes("CharacterSheetResponseMessage", pack(bind, "corellia", "tatooine", home, "tatooine", u"", 0, 12345, 1));
            CHECK(textOf(sheet->getTextPvp()) == "cs.faction_neutral", "an unknown faction crc leaves the text alone");
            feed.bytes("CharacterSheetResponseMessage", pack(bind, "corellia", "tatooine", home, "tatooine", u"", 0, 0x16148850, 5));
            CHECK(textOf(sheet->getTextPvp()) == "cs.faction_neutral", "an unknown status leaves the text alone");
            // no bind planet, no home planet, invalid bank planet
            feed.bytes("CharacterSheetResponseMessage", pack(bind, "", "INVALID_BANK_LOCATION", home, "", u"", 0, 0, 0));
            CHECK(textOf(sheet->getTextHome()) == "cs.homeless", "no home planet: homeless");
            CHECK(textOf(sheet->getTextBindLocation()) == "cs.unknown", "no bind planet: unknown (and the invalid bank writes 'unknown' into the BIND widget as the original does)");
            CHECK(textOf(sheet->getTextBankLocation()) == "Tatooine", "the bank text is untouched by an invalid planet");
            feed.bytes("CharacterSheetResponseMessage", pack(bind, "corellia", "", home, "corellia", u"", 4, 0, 0));
            CHECK(textOf(sheet->getTextBindLocation()) == "cs.unknown", "an empty bank planet also writes 'unknown' into the bind widget");
        }
        // the stat migration button
        {
            struct Sink
            {
                MessageDispatch::Callback callback;
                std::vector<int64_t> got;
                Sink() { callback.connect(*this, &Sink::on, static_cast<SwgCuiCharacterMessages::ShowStatMigration *>(nullptr)); }
                void on(const NetworkId &id) { got.push_back(id.getValue()); }
            } sink;
            sheet->OnButtonPressed(sheet->getTextBio());
            CHECK(sink.got.empty(), "another widget does nothing");
            sheet->OnButtonPressed(sheet->getButtonStatMigration());
            CHECK(sink.got.size() == 1 && sink.got[0] == 777, "ShowStatMigration carries the player's id");
            game.player = false;
            sheet->OnButtonPressed(sheet->getButtonStatMigration());
            CHECK(sink.got.size() == 1, "no player, no message");
            game.player = true;
        }
        SwgCuiCharacterHost::setHost(nullptr);
        sheet->deactivate();
        CHECK(!sheet->isActive(), "deactivated");
        sheet->release();
        CuiManagersHost::setHost(nullptr);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------------------
    // [ClientImprovements] fastCharacterSheet (an improvement, new code): the hidden first opening is shown by the server's CharacterSheetResponseMessage instead
    // of only by the 2 s timer; off, the answer shows nothing (v1.0); on, the timer still shows it without an answer; offline is never hidden
    Archive::ByteStream packEmptySheetAnswer()
    {
        Archive::ByteStream b;
        Archive::put(b, static_cast<uint16_t>(13));
        Archive::put(b, static_cast<uint32_t>(GameNetworkMessage::calculateType("CharacterSheetResponseMessage")));
        Archive::put(b, static_cast<int32_t>(0));
        Archive::put(b, static_cast<int32_t>(0));
        for (int vector = 0; vector < 3; ++vector)
        {
            Archive::put(b, 0.0f); Archive::put(b, 0.0f); Archive::put(b, 0.0f);
            Archive::put(b, std::string(vector == 1 ? "tatooine" : ""));     // bind, bank and home planets
        }
        Archive::put(b, std::u16string());
        Archive::put(b, static_cast<int32_t>(3));                           // lots
        Archive::put(b, static_cast<int32_t>(0));
        Archive::put(b, static_cast<int32_t>(0));
        return b;
    }

    void testCharacterSheetShowOnAnswer()
    {
        std::printf("-- SwgCuiCharacterSheet: [ClientImprovements] fastCharacterSheet\n");
        nm::installLocalization(tables());
        nm::TestHost game;
        game.player = true;
        game.playerCreature = true;
        game.playerId = NetworkId(static_cast<int64_t>(777));
        game.offline = false;
        CuiManagersHost::setHost(&game);
        TestHost host;
        host.creature.name = W("Luke");
        host.creature.networkId = NetworkId(static_cast<int64_t>(777));
        SwgCuiCharacterHost::setHost(&host);
        CHECK(!SwgCuiCharacterSheet::isShowOnAnswer(), "off by default (the v1.0 path)");

        struct Case { bool on; bool answer; float firstUpdate; bool shownAfterFirst; const char *what; };
        const Case cases[] = {
            { false, true,  0.1f, false, "off: the answer shows nothing, the 2 s timer decides (v1.0)" },
            { true,  true,  0.1f, true,  "on: the answer shows the first opening at once" },
            { true,  false, 1.0f, false, "on without an answer: still hidden after 1 s, the timer shows it at 2 s" },
        };
        for (size_t c = 0; c < sizeof(cases) / sizeof(cases[0]); ++c)
        {
            const Case &k = cases[c];
            SwgCuiCharacterSheet::resetEnabledTimerForTest();
            SwgCuiCharacterSheet::setShowOnAnswer(k.on);
            UIPage *page = loadPage(kSheetDoc, "sheet");
            CHECK(page != nullptr, "sheet page loads (%s)", k.what);
            if (!page)
                continue;
            SwgCuiCharacterSheet *sheet = new SwgCuiCharacterSheet(*page);
            sheet->fetch();
            static_cast<TestTable *>(sheet->getTableFactions())->model = makeModel();
            sheet->activate(nullptr);
            CHECK(!page->IsVisible() && !SwgCuiCharacterSheet::isShowEnabled(), "hidden on activation (%s)", k.what);
            MessageDispatch::Emitter emitter;
            Feed feed = { *sheet, emitter };
            // another answer first: only the character sheet's answer shows it
            feed("FactionResponseMessage", FactionResponseMessage("rebel", 1, 2, 3, std::vector<std::string>(), std::vector<float>()));
            CHECK(!page->IsVisible(), "a faction answer does not show it (%s)", k.what);
            if (k.answer)
            {
                feed.bytes("CharacterSheetResponseMessage", packEmptySheetAnswer());
                CHECK(textOf(sheet->getTextLotsAvailable()) == "3", "the answer fills the sheet (%s)", k.what);
            }
            CHECK(page->IsVisible() == (k.on && k.answer) && SwgCuiCharacterSheet::isShowEnabled() == (k.on && k.answer), "after the answer (%s)", k.what);
            sheet->update(k.firstUpdate);
            CHECK(page->IsVisible() == k.shownAfterFirst || (k.on && k.answer), "after %.1f s (%s)", static_cast<double>(k.firstUpdate), k.what);
            sheet->update(2.0f);
            CHECK(page->IsVisible() && SwgCuiCharacterSheet::isShowEnabled(), "shown once 2 s have passed (%s)", k.what);
            // a later opening is shown at once in both paths
            sheet->deactivate();
            sheet->activate(nullptr);
            CHECK(page->IsVisible(), "a later opening is not hidden (%s)", k.what);
            sheet->deactivate();
            sheet->release();
        }

        // offline mode never hides the sheet, with the improvement on too
        SwgCuiCharacterSheet::resetEnabledTimerForTest();
        SwgCuiCharacterSheet::setShowOnAnswer(true);
        game.offline = true;
        if (UIPage *page = loadPage(kSheetDoc, "sheet"))
        {
            page->SetVisible(true);
            SwgCuiCharacterSheet *sheet = new SwgCuiCharacterSheet(*page);
            sheet->fetch();
            static_cast<TestTable *>(sheet->getTableFactions())->model = makeModel();
            sheet->activate(nullptr);
            CHECK(page->IsVisible() && !SwgCuiCharacterSheet::isShowEnabled(), "offline: shown, the timer untouched");
            sheet->deactivate();
            sheet->release();
        }
        SwgCuiCharacterSheet::setShowOnAnswer(false);
        SwgCuiCharacterSheet::resetEnabledTimerForTest();
        SwgCuiCharacterHost::setHost(nullptr);
        CuiManagersHost::setHost(nullptr);
    }
    // ---------------------------------------------------------------------------------------------------------------------------------------------------------------
    // skill data for the skills screens
    //   NAME, PARENT, GRAPH, GOD, TITLE, PROF, HIDDEN, MONEY, POINTS, REQCOUNT, REQUIRED, PRECLUSION, XPTYPE, XPCOST, XPCAP, MISSIONS, APPR, SPECIES, JEDI, COMMANDS, MODS, GRANT, REVOKE
    void installSkills(LayeredProvider &prov)
    {
        std::vector<std::vector<std::string> > rows;
        #define SROW(...) { std::string a[] = { __VA_ARGS__ }; rows.push_back(std::vector<std::string>(a, a + 23)); }
        SROW("prof_a",        "",       "4", "0", "0", "1", "0", "0", "0", "0", "",              "", "",         "0",   "0", "", "0", "", "0", "",               "",                "", "")
        SROW("prof_a_novice", "prof_a", "0", "0", "0", "0", "0", "0", "1", "0", "",              "", "combat",   "100", "0", "", "0", "", "0", "cert_alpha,mm",   "agility=5",       "", "")
        SROW("prof_a_one",    "prof_a", "0", "0", "0", "0", "0", "0", "2", "1", "prof_a_novice", "", "combat",   "200", "0", "", "0", "", "0", "",               "agility=2",       "", "")
        SROW("prof_b",        "",       "4", "0", "0", "1", "0", "0", "0", "0", "",              "", "",         "0",   "0", "", "0", "", "0", "",               "",                "", "")
        SROW("prof_b_novice", "prof_b", "0", "0", "0", "0", "0", "0", "1", "0", "",              "", "crafting", "50",  "0", "", "0", "", "0", "",               "",                "", "")
        SROW("prof_hidden",   "",       "4", "0", "0", "1", "1", "0", "0", "0", "",              "", "",         "0",   "0", "", "0", "", "0", "",               "",                "", "")
        SROW("prof_jedi",     "",       "4", "0", "0", "1", "0", "0", "0", "0", "",              "", "",         "0",   "0", "", "0", "", "2", "",               "",                "", "")
        SROW("prof_gone",     "prof_b", "0", "0", "0", "0", "0", "0", "1", "0", "",              "", "unobtainable", "10", "0", "", "0", "", "0", "",           "",                "", "")
        #undef SROW
        SyntheticTables::addSkillTables(prov.files);
        prov.files["datatables/skill/skills.iff"] = SyntheticTables::skillTable(rows);
    }

    std::map<std::string, std::map<std::string, std::string> > skillTables()
    {
        std::map<std::string, std::map<std::string, std::string> > t = tables();
        t["skl_n"]["prof_a"] = "Prof A";
        t["skl_n"]["prof_a_novice"] = "Novice A";
        t["skl_n"]["prof_a_one"] = "One A";
        t["skl_n"]["prof_b"] = "Prof B";
        t["skl_n"]["prof_b_novice"] = "Novice B";
        t["skl_n"]["prof_gone"] = "Gone";
        t["skl_n"]["prof_hidden"] = "Hidden Prof";
        t["skl_n"]["prof_jedi"] = "Jedi Prof";
        t["exp_n"]["crafting"] = "Crafting";
        t["ui_skl"]["acquire_exp_prose"] = "%TU needs %DI";
        t["ui_skl"]["exp_prose"] = "have %DI";
        t["cmd_n"]["mm"] = "Command mm";
        return t;
    }

    UIBaseObject *childAt(UIDataSourceContainer &container, size_t index)
    {
        UIBaseObject::UIObjectList list;
        container.GetChildren(list);
        UIBaseObject::UIObjectList::iterator it = list.begin();
        std::advance(it, static_cast<std::ptrdiff_t>(index));
        return *it;
    }

    const UStr &cellText(UITableModelDefault &model, int row, int col, UIString &scratch)
    {
        model.GetValueAtText(row, col, scratch);
        return scratch;
    }

    void testExpMonitor()
    {
        std::printf("-- SwgCuiExpMonitor / SwgCuiExpMonitorBox\n");
        nm::installLocalization(skillTables());
        LayeredProvider prov;
        installSkills(prov);
        if (SkillManager::isInstalled())
            SkillManager::remove();
        nm::resetDataTables();
        IffSource::setProvider(&prov);
        SkillManager::install();
        const SkillObject *novA = SkillManager::getInstance().getSkill("prof_a_novice");
        CHECK(novA != nullptr, "skills load");
        if (!novA)
            return;

        nm::TestHost game;
        CuiManagersHost::setHost(&game);
        TestHost host;
        SwgCuiCharacterHost::setHost(&host);
        if (!CurrentUserOptionManager::isInstalled())
            CurrentUserOptionManager::install();
        if (!LocalMachineOptionManager::isInstalled())
            LocalMachineOptionManager::install();
        CuiSkillManager::resetForTest();
        CuiSkillManager::install();

        // one monitor page of 200 pixels with a bar page inside it
        UIPage *page = loadPage("<Page Name='top'><Page Name='mon' Size='200,20'><Data Name='CodeData' comboSkill='comboSkill' textExp='textExp' pageBar='pageBar' colorComplete='1,2,3' colorDefault='4,5,6'/>"
                                "<ComboBox Name='comboSkill'/><Text Name='textExp'/><Page Name='pageBar' Size='0,10'/></Page></Page>", "mon");
        CHECK(page != nullptr, "monitor page loads");
        if (!page)
            return;
        SwgCuiExpMonitor *mon = new SwgCuiExpMonitor(*page, 0);
        mon->fetch();
        CHECK(mon->isUpdating() && !mon->isInitialized(), "a new monitor waits for the player");
        CHECK((mon->getTextExp()->GetFlags() & UIText::F_PreLocalized) != 0, "textExp is pre-localized");

        // no player yet: nothing happens
        game.playerCreature = false;
        mon->update(0.1f);
        CHECK(!mon->isInitialized() && mon->isUpdating(), "no creature: still waiting");

        // a creature without any skill: still waiting (the original tests the node count of the creature's skill set, creature +0x608)
        game.playerCreature = true;
        mon->update(0.1f);
        CHECK(!mon->isInitialized() && mon->isUpdating(), "a creature that owns no skill: still waiting");

        // the player appears with a skill (prof_gone: owning it changes nothing in the list, it is "unobtainable"): the list is built from the acquirable skills,
        // sorted by the localized name
        game.skills.insert(SkillManager::getInstance().getSkill("prof_gone"));
        game.skillOrder.push_back(SkillManager::getInstance().getSkill("prof_gone"));
        game.experience["combat"] = 40;
        game.experience["crafting"] = 70;
        mon->activate(nullptr);
        mon->update(0.1f);
        CHECK(mon->isInitialized() && !mon->isUpdating(), "initialised, no more updating");
        TestCombo *combo = static_cast<TestCombo *>(mon->getComboSkill());
        // acquirable: prof_a_novice, prof_b_novice (prof_a_one needs the novice box, prof_gone is "unobtainable", professions are not acquirable)
        std::vector<std::string> values;
        for (size_t i = 0; i < combo->items.size(); ++i)
            values.push_back(combo->items[i].second);
        CHECK(values.size() == 2 && values[0] == "prof_a_novice" && values[1] == "prof_b_novice", "combo items: %d [%s]", static_cast<int>(values.size()), values.empty() ? "-" : values[0].c_str());
        CHECK(combo->selected == 0, "the first entry is selected");
        // the bar: 200 * 40 / 100 = 80 pixels in the default colour; the name of the experience next to it; the remembered skill is the first one
        CHECK(mon->getPageBar()->GetWidth() == 80, "bar width %d", mon->getPageBar()->GetWidth());
        CHECK(textOf(mon->getTextExp()) == "Combat", "experience name [%s]", textOf(mon->getTextExp()).c_str());
        CHECK(CuiSkillManager::getExpMonitorSkill(0) == "prof_a_novice", "the monitor slot remembers the skill");
        const UIColor def = mon->getColorDefault(), complete = mon->getColorComplete();
        CHECK(mon->getPageBar()->GetColor().r == def.r && mon->getPageBar()->GetColor().g == def.g && mon->getPageBar()->GetColor().b == def.b, "default colour");
        CHECK(!(def.r == complete.r && def.g == complete.g && def.b == complete.b), "the two colours differ");

        // the second entry: crafting 70 / 50 -> complete: full width and the complete colour
        host.comboSetSelectedIndex(*combo, 1, true);
        mon->OnGenericSelectionChanged(combo);
        CHECK(mon->getPageBar()->GetWidth() == 200, "complete bar is full width: %d", mon->getPageBar()->GetWidth());
        CHECK(mon->getPageBar()->GetColor().r == complete.r && mon->getPageBar()->GetColor().g == complete.g && mon->getPageBar()->GetColor().b == complete.b, "complete colour");
        CHECK(textOf(mon->getTextExp()) == "Crafting", "experience name follows");
        CHECK(CuiSkillManager::getExpMonitorSkill(0) == "prof_b_novice", "the slot follows the selection");

        // 33 of 100: the x87 chain 200 * 33 / 100 = 66
        game.experience["combat"] = 33;
        host.comboSetSelectedIndex(*combo, 0, true);
        mon->onExperienceChanged(*reinterpret_cast<const PlayerObject *>(&host));
        CHECK(mon->getPageBar()->GetWidth() == 66, "33/100 of 200: %d", mon->getPageBar()->GetWidth());
        // no experience at all counts as 0
        game.experience.clear();
        mon->OnGenericSelectionChanged(combo);
        CHECK(mon->getPageBar()->GetWidth() == 0, "no experience: empty bar");
        // another widget's selection does nothing (the width stays)
        game.experience["combat"] = 100;
        mon->OnGenericSelectionChanged(mon->getTextExp());
        CHECK(mon->getPageBar()->GetWidth() == 0, "OnGenericSelectionChanged ignores other widgets");
        game.isPlayerObjectFlag = false;
        mon->onExperienceChanged(*reinterpret_cast<const PlayerObject *>(&host));
        CHECK(mon->getPageBar()->GetWidth() == 0, "experience of another player is ignored");
        game.isPlayerObjectFlag = true;
        mon->onExperienceChanged(*reinterpret_cast<const PlayerObject *>(&host));
        CHECK(mon->getPageBar()->GetWidth() == 200, "100 of 100 is complete: %d", mon->getPageBar()->GetWidth());

        // deactivation re-arms the wait
        mon->deactivate();
        CHECK(!mon->isInitialized() && mon->isUpdating(), "deactivated: waiting again");
        mon->release();

        // the box: one monitor per child page of "comp"
        UIPage *boxPage = loadPage("<Page Name='top'><Page Name='box' Size='200,60'><Data Name='CodeData' comp='comp'/>"
                                   "<Page Name='comp'>"
                                   "<Page Name='m0' Size='200,20'><Data Name='CodeData' comboSkill='combo' pageBar='bar'/><ComboBox Name='combo'/><Page Name='bar'/></Page>"
                                   "<Page Name='m1' Size='200,20'><Data Name='CodeData' comboSkill='combo' pageBar='bar'/><ComboBox Name='combo'/><Page Name='bar'/></Page>"
                                   "<Text Name='notAPage'/>"
                                   "<Page Name='m2' Size='200,20'><Data Name='CodeData' comboSkill='combo' pageBar='bar'/><ComboBox Name='combo'/><Page Name='bar'/></Page>"
                                   "</Page></Page></Page>", "box");
        CHECK(boxPage != nullptr, "box page loads");
        if (boxPage)
        {
            SwgCuiExpMonitorBox *box = new SwgCuiExpMonitorBox(*boxPage);
            box->fetch();
            CHECK(box->getMonitors().size() == 3, "three monitors: %d", static_cast<int>(box->getMonitors().size()));
            for (size_t i = 0; i < box->getMonitors().size(); ++i)
                CHECK(box->getMonitors()[i]->getIndex() == static_cast<int>(i), "monitor %d numbered in order of the child pages", static_cast<int>(i));
            CHECK(box->isStickyVisible() && box->isCloseable() && box->isCloseDeactivates(), "box states");
            host.log.clear();
            box->activate(nullptr);
            CHECK(host.useExpMonitor && host.log.size() == 1 && host.log[0] == "useExpMonitor:1", "activation switches the preference on");
            CHECK(box->getMonitors()[0]->isActive() && box->getMonitors()[2]->isActive(), "every monitor is activated");
            box->deactivate();
            CHECK(!box->getMonitors()[0]->isActive(), "and deactivated");
            box->release();
        }
        SwgCuiCharacterHost::setHost(nullptr);
        CuiManagersHost::setHost(nullptr);
        CuiSkillManager::remove();
    }

    // A former bug: "type yes" in the surrender box did nothing.  CuiSkillManager::install connects onDeleteSkillConfirmation to the box's
    // DeleteSkillConfirmation message; the box's confirm must end in the surrenderSkill command with the skill name.
    void testSurrenderReachesServer()
    {
        std::printf("-- the surrender confirmation reaches CuiSkillManager and the server command\n");
        nm::installLocalization(tables());
        LayeredProvider prov;
        installSkills(prov);
        if (SkillManager::isInstalled())
            SkillManager::remove();
        nm::resetDataTables();
        IffSource::setProvider(&prov);
        SkillManager::install();
        CHECK(SkillManager::getInstance().getSkill("prof_a_novice") != nullptr, "skills load");

        nm::TestHost game;
        game.playerCreature = true;
        CuiManagersHost::setHost(&game);
        CuiSkillManager::resetForTest();
        CuiSkillManager::install();
        SwgCuiCharacterSetup::installSkillManagerReceivers();
        SwgCuiCharacterSetup::installSkillManagerReceivers();          // once per process: a second call connects nothing more

        UIPage *page = loadPage("<Page Name='top'><Page Name='confirm'><Data Name='CodeData' buttonOk='ok' buttonCancel='cancel' textBox='box' textInstructions='instr'/>"
                                "<Button Name='ok'/><Button Name='cancel'/><Textbox Name='box'/><Text Name='instr'/></Page></Page>", "confirm");
        CHECK(page != nullptr, "page loads");
        if (page)
        {
            CuiDeleteSkillConfirmation *c = new CuiDeleteSkillConfirmation(*page);
            c->fetch();
            c->setSkill("prof_a_novice");
            c->activate(nullptr);
            c->getTextBox()->SetLocalText(W("yes"));
            c->OnButtonPressed(c->getButtonOk());
            CHECK(game.commands.size() == 1, "one command after yes + ok (got %u)", static_cast<unsigned>(game.commands.size()));
            if (game.commands.size() == 1)
            {
                const nm::SentCommand &sent = game.commands[0];
                CHECK(sent.byName && sent.name == "surrenderSkill" && sent.params == W("prof_a_novice"), "surrenderSkill prof_a_novice: [%s] [%s]", sent.name.c_str(),
                      nm::N(sent.params).c_str());
            }
            game.commands.clear();
            c->activate(nullptr);
            c->OnButtonPressed(c->getButtonCancel());
            CHECK(game.commands.empty(), "cancel sends nothing");
            c->release();
        }
        CuiManagersHost::setHost(nullptr);
        CuiSkillManager::remove();
    }

    void testMyStatsAndLists()
    {
        std::printf("-- SwgCuiSkills2MyStats / SwgCuiSkills2ProfessionList / SwgCuiSkills2\n");
        nm::installLocalization(skillTables());
        LayeredProvider prov;
        installSkills(prov);
        if (SkillManager::isInstalled())
            SkillManager::remove();
        nm::resetDataTables();
        IffSource::setProvider(&prov);
        SkillManager::install();

        nm::TestHost game;
        CuiManagersHost::setHost(&game);
        TestHost host;
        SwgCuiCharacterHost::setHost(&host);
        CuiSkillManager::resetForTest();
        CuiSkillManager::install();

        // ---- my stats -----------------------------------------------------------------------------------------------------------------------------------------------
        UIPage *statsPage = loadPage("<Page Name='top'><Page Name='stats'><Data Name='CodeData' tableMods='mods' tableExp='exp' tableCerts='certs' checkExpMonitor='check'/>"
                                     "<Table Name='mods'/><Table Name='exp'/><Table Name='certs'/><Checkbox Name='check'/></Page></Page>", "stats");
        CHECK(statsPage != nullptr, "stats page loads");
        if (!statsPage)
            return;
        SwgCuiSkills2MyStats *stats = new SwgCuiSkills2MyStats(*statsPage);
        stats->fetch();
        TestTable *mods = static_cast<TestTable *>(stats->getTableMods());
        TestTable *exps = static_cast<TestTable *>(stats->getTableExp());
        TestTable *certs = static_cast<TestTable *>(stats->getTableCerts());
        mods->model = makeModel();
        exps->model = makeModel();
        certs->model = makeModel();
        game.playerCreature = true;
        host.skillMods.push_back({ "agility", 5, 0 });
        host.skillMods.push_back({ "private_x", 9, 0 });
        host.skillMods.push_back({ "Private_Y", 9, 0 });
        host.skillMods.push_back({ "unknown_mod", -3, 2 });
        host.experience.push_back({ "combat", 120 });
        host.commands.push_back("cert_alpha");
        host.commands.push_back("other");
        host.commands.push_back("CERT_UPPER");
        host.useExpMonitor = true;
        stats->activate(nullptr);
        UIString a, b;
        UITableModelDefault *m = mods->model;
        CHECK(m->GetRowCount() == 2, "mods: the private_ modifiers are skipped: %d rows", m->GetRowCount());
        if (m->GetRowCount() == 2)
        {
            CHECK(UiN(cellText(*m, 0, 0, a)) == "Agility" && UiN(cellText(*m, 0, 1, b)) == "+5", "agility row [%s] [%s]", UiN(a).c_str(), UiN(b).c_str());
            // the second row: the unknown modifier localizes to the "[table]:name" fallback; value -3 with bonus 2: "%+d/%+d" of (value, value + bonus)
            CHECK(UiN(cellText(*m, 1, 1, b)) == "-3/-1", "bonus row [%s]", UiN(b).c_str());
            UIString tip;
            m->GetTooltipAt(0, 0, tip);
            CHECK(UiN(tip) == "Agility\nAgility description", "tooltip [%s]", UiN(tip).c_str());
        }
        m = exps->model;
        CHECK(m->GetRowCount() == 1 && UiN(cellText(*m, 0, 0, a)) == "Combat" && UiN(cellText(*m, 0, 1, b)) == "+120", "experience row [%s] [%s]", UiN(a).c_str(), UiN(b).c_str());
        m = certs->model;
        CHECK(m->GetRowCount() == 1 && UiN(cellText(*m, 0, 0, a)) == "Certified alpha", "one certification (prefix match is case sensitive): %d", m->GetRowCount());
        CHECK(stats->getCheckExpMonitor()->IsChecked(), "the check box follows the preference");
        host.useExpMonitor = false;
        stats->updateExpMonitorCheckbox();
        CHECK(!stats->getCheckExpMonitor()->IsChecked(), "...and its callback");
        host.log.clear();
        stats->getCheckExpMonitor()->SetChecked(true, false);
        stats->OnCheckboxSet(stats->getCheckExpMonitor());
        CHECK(host.useExpMonitor && host.log.back() == "useExpMonitor:1", "checking switches the preference on");
        stats->getCheckExpMonitor()->SetChecked(false, false);
        stats->OnCheckboxUnset(stats->getCheckExpMonitor());
        CHECK(!host.useExpMonitor, "unchecking switches it off");
        // the player-object change messages
        host.experience.push_back({ "crafting", 4 });
        SwgCuiCharacterMessages::emitExperienceChanged(*reinterpret_cast<const PlayerObject *>(&host));
        CHECK(exps->model->GetRowCount() == 2, "ExperienceChanged refreshes the experience table");
        host.commands.push_back("cert_more");
        SwgCuiCharacterMessages::emitCommandsChanged(*reinterpret_cast<const PlayerObject *>(&host));
        CHECK(certs->model->GetRowCount() == 2, "CommandsChanged refreshes the certifications");
        game.isPlayerObjectFlag = false;
        host.experience.clear();
        SwgCuiCharacterMessages::emitExperienceChanged(*reinterpret_cast<const PlayerObject *>(&host));
        CHECK(exps->model->GetRowCount() == 2, "another player's experience is ignored");
        game.isPlayerObjectFlag = true;
        stats->deactivate();
        host.experience.push_back({ "x", 1 });
        SwgCuiCharacterMessages::emitExperienceChanged(*reinterpret_cast<const PlayerObject *>(&host));
        CHECK(exps->model->GetRowCount() == 2, "deactivated: no longer listening");
        stats->release();

        // ---- the profession list ----------------------------------------------------------------------------------------------------------------------------------
        UIPage *listPage = loadPage("<Page Name='top'><Page Name='list'><Data Name='CodeData' tree='tree' iconPathMyProfession='/icons.mine'/><TreeView Name='tree'/></Page></Page>", "list");
        CHECK(listPage != nullptr, "list page loads");
        if (listPage)
        {
            game.playerCreature = true;
            game.jediState = 0;
            SwgCuiSkills2ProfessionList *list = new SwgCuiSkills2ProfessionList(*listPage);
            list->fetch();
            TestTree *tree = static_cast<TestTree *>(list->getTree());
            tree->container = new UIDataSourceContainer;
            tree->container->Attach(nullptr);
            CHECK(list->getIconPath() == "/icons.mine", "icon path");
            list->setOwnedOnly(false);
            std::vector<std::string> names;
            for (size_t i = 0; i < tree->container->GetChildCount(); ++i)
                names.push_back(childAt(*tree->container, i)->GetName());
            // every non hidden profession the jedi state allows: prof_a, prof_b (not prof_hidden, not prof_jedi); order: single chains first, by localized name
            CHECK(names.size() == 2 && names[0] == "prof_a" && names[1] == "prof_b", "professions listed: %d (%s)", static_cast<int>(names.size()), names.empty() ? "-" : names[0].c_str());
            CHECK(tree->selectedRow == 0, "the first row is selected");
            CHECK(CuiSkillManager::getSelectedProfession() == "", "no node known to the stand-in tree: both selections cleared");
            list->setOwnedOnly(true);
            CHECK(tree->container->GetChildCount() == 0, "nothing owned: owned-only list is empty (%d)", static_cast<int>(tree->container->GetChildCount()));
            // the jedi state opens the jedi profession
            game.jediState = 2;
            list->setOwnedOnly(false);
            names.clear();
            for (size_t i = 0; i < tree->container->GetChildCount(); ++i)
                names.push_back(childAt(*tree->container, i)->GetName());
            CHECK(std::find(names.begin(), names.end(), std::string("prof_jedi")) != names.end(), "jedi state 2 lists the jedi profession");
            // owned professions: the parent of every owned skill
            const SkillObject *novA = SkillManager::getInstance().getSkill("prof_a_novice");
            game.skillOrder.push_back(novA);
            game.skills.insert(novA);
            std::vector<const SkillObject *> owned;
            SwgCuiSkills2ProfessionList::getOwnedProfessions(owned);
            CHECK(owned.size() == 1 && owned[0] == SkillManager::getInstance().getSkill("prof_a"), "owned professions");
            list->setOwnedOnly(true);
            CHECK(tree->container->GetChildCount() == 1, "owned only: prof_a (%d)", static_cast<int>(tree->container->GetChildCount()));
            std::string icon;
            if (tree->container->GetChildCount() == 1)
                childAt(*tree->container, 0)->GetPropertyNarrow(UILowerString("Icon"), icon);
            CHECK(icon == "/icons.mine", "owned professions carry the icon");
            // a selected node selects its profession
            tree->rows.clear();
            tree->rows.push_back(childAt(*tree->container, 0));
            tree->selectedRow = 0;
            list->updateSelection();
            CHECK(CuiSkillManager::getSelectedProfession() == "prof_a", "the selected row's profession: [%s]", CuiSkillManager::getSelectedProfession().c_str());
            list->release();
        }

        // ---- the skills window --------------------------------------------------------------------------------------------------------------------------------------
        // (the three pages of SwgCuiSkills2 are built by the tests above; the window itself only switches the list between "owned" and "all")
        SwgCuiCharacterHost::setHost(nullptr);
        CuiManagersHost::setHost(nullptr);
        CuiSkillManager::remove();
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------------------
    // the profession graph and the profession page
    void installGraphSkills(LayeredProvider &prov)
    {
        std::vector<std::vector<std::string> > rows;
        #define SROW(...) { std::string a[] = { __VA_ARGS__ }; rows.push_back(std::vector<std::string>(a, a + 23)); }
        //   NAME            PARENT      GRAPH GOD TITLE PROF HID MONEY PTS CNT REQUIRED         PRECL XPTYPE  XPCOST CAP ...
        SROW("prof_g",         "",         "4", "0", "0", "1", "0", "0", "0", "0", "",                "", "",       "0",   "0", "", "0", "", "0", "", "", "", "")
        SROW("prof_g_novice",  "prof_g",   "4", "0", "0", "0", "0", "0", "1", "0", "",                "", "combat", "100", "0", "", "0", "", "0", "", "", "", "")
        SROW("prof_g_master",  "prof_g",   "4", "0", "0", "0", "0", "0", "9", "0", "",                "", "combat", "900", "0", "", "0", "", "0", "", "", "", "")
        SROW("g_a1",           "prof_g",   "4", "0", "0", "0", "0", "0", "2", "0", "",                "", "combat", "40",  "0", "", "0", "", "0", "", "", "", "")
        SROW("g_a2",           "g_a1",     "4", "0", "0", "0", "0", "0", "2", "1", "g_a1",            "", "combat", "80",  "0", "", "0", "", "0", "", "", "", "")
        SROW("g_a3",           "g_a2",     "4", "0", "0", "0", "0", "0", "2", "1", "g_a2",            "", "combat", "160", "0", "", "0", "", "0", "", "", "", "")
        SROW("g_a4",           "g_a3",     "4", "0", "0", "0", "0", "0", "2", "1", "g_a3",            "", "combat", "320", "0", "", "0", "", "0", "", "", "", "")
        SROW("g_b1",           "prof_g",   "4", "0", "0", "0", "0", "0", "3", "0", "",                "", "crafting", "10", "0", "", "0", "", "0", "", "", "", "")
        SROW("g_b2",           "g_b1",     "4", "0", "0", "0", "0", "0", "3", "1", "g_b1",            "", "crafting", "20", "0", "", "0", "", "0", "", "", "", "")
        SROW("g_b3",           "g_b2",     "4", "0", "0", "0", "0", "0", "3", "1", "g_b2",            "", "crafting", "30", "0", "", "0", "", "0", "", "", "", "")
        SROW("g_b4",           "g_b3",     "4", "0", "0", "0", "0", "0", "3", "1", "g_b3",            "", "crafting", "40", "0", "", "0", "", "0", "", "", "", "")
        // a second profession whose novice box needs the master of prof_g and whose master box follows the last box of the first discipline
        SROW("prof_h",         "",         "4", "0", "0", "1", "0", "0", "0", "0", "",                "", "",       "0",   "0", "", "0", "", "0", "", "", "", "")
        SROW("prof_h_novice",  "prof_h",   "4", "0", "0", "0", "0", "0", "1", "1", "prof_g_master",   "", "combat", "100", "0", "", "0", "", "0", "", "", "", "")
        // a skill without an experience requirement (no profession, no parent): the profession page shows no cost bar for it
        // (its two commands' localized names sort the other way round than the command names: the commands table sorts on the localized names)
        SROW("g_free",         "",         "4", "0", "0", "0", "0", "0", "1", "0", "",                "", "",       "0",   "0", "", "0", "", "0", "zcmd,acmd", "", "", "")
        #undef SROW
        SyntheticTables::addSkillTables(prov.files);
        prov.files["datatables/skill/skills.iff"] = SyntheticTables::skillTable(rows);
    }

    void testGraphAndProfession()
    {
        std::printf("-- SwgCuiSkills2ProfessionGraph / SwgCuiSkills2Profession / SwgCuiSkills2\n");
        std::map<std::string, std::map<std::string, std::string> > t = skillTables();
        t["skl_n"]["prof_g"] = "Prof G";
        t["skl_n"]["prof_g_novice"] = "Novice G";
        t["skl_n"]["prof_g_master"] = "Master G";
        t["skl_n"]["g_a1"] = "Alpha:One";
        t["skl_n"]["g_a2"] = "Alpha Two";
        t["skl_n"]["g_a3"] = "Alpha Three";
        t["skl_n"]["g_a4"] = "Alpha Four";
        t["skl_n"]["g_b1"] = "Beta One";
        t["skl_n"]["g_b2"] = "Beta Two";
        t["skl_n"]["g_b3"] = "Beta Three";
        t["skl_n"]["g_b4"] = "Beta Four";
        t["skl_n"]["prof_h"] = "Prof H";
        t["skl_n"]["prof_h_novice"] = "Novice H";
        t["ui_skl"]["skill_to_prefix"] = "To: ";
        t["cmd_n"]["acmd"] = "Zulu command";
        t["cmd_n"]["zcmd"] = "Alpha command";
        nm::installLocalization(t);
        LayeredProvider prov;
        installGraphSkills(prov);
        if (SkillManager::isInstalled())
            SkillManager::remove();
        nm::resetDataTables();
        IffSource::setProvider(&prov);
        SkillManager::install();
        SkillManager &sm = SkillManager::getInstance();
        CHECK(sm.getSkill("g_a4") != nullptr && sm.getSkill("prof_g")->getNextSkillBoxes().size() == 4, "graph skills load");

        nm::TestHost game;
        game.playerCreature = true;
        game.experience["combat"] = 45;
        CuiManagersHost::setHost(&game);
        TestHost host;
        host.totalSkillPoints = 40;
        SwgCuiCharacterHost::setHost(&host);
        if (!CurrentUserOptionManager::isInstalled())
            CurrentUserOptionManager::install();
        if (!LocalMachineOptionManager::isInstalled())
            LocalMachineOptionManager::install();
        CuiSkillManager::resetForTest();
        CuiSkillManager::install();

        // ---- the 4x4 graph ---------------------------------------------------------------------------------------------------------------------------------------
        std::string keys;
        const std::string body = CharTest::graphPageBody(4, keys);
        UIPage *page = loadPage("<Page Name='top'><Page Name='graph' Size='400,300'><Data Name='CodeData'" + keys + "/>" + body + "</Page></Page>", "graph");
        CHECK(page != nullptr, "graph page loads");
        if (!page)
            return;
        SwgCuiSkills2ProfessionGraph *graph = new SwgCuiSkills2ProfessionGraph(*page, 4);
        graph->fetch();
        CHECK(graph->getGraphType() == 4 && graph->getBox(3, 3) != nullptr && graph->getBar(3, 3) != nullptr && graph->getBarNovice() != nullptr, "all boxes and bars of a 4x4 graph exist");
        CHECK(graph->getBox(0, 0)->IsToggleButton(), "the boxes are toggle buttons");
        graph->onSelectedProfessionChanged("prof_g");
        CHECK(UiN(graph->getButtonNovice()->GetText()) == "Novice G" && UiN(graph->getButtonMaster()->GetText()) == "Master G", "novice and master boxes");
        CHECK(graph->getButtonNovice()->GetName() == "prof_g_novice" && graph->getBox(0, 0)->GetName() == "g_a1" && graph->getBox(0, 3)->GetName() == "g_a4" &&
                  graph->getBox(1, 0)->GetName() == "g_b1" && graph->getBox(1, 3)->GetName() == "g_b4", "boxes are named after their skills (row 0: g_a1 .. g_a4, row 1: g_b1 .. g_b4)");
        CHECK(UiN(graph->getBox(0, 0)->GetText()) == "Alpha\nOne", "the first ':' of a skill name becomes a line break: [%s]", UiN(graph->getBox(0, 0)->GetText()).c_str());
        CHECK(UiN(graph->getBox(0, 2)->GetText()) == "Alpha Three" && UiN(graph->getBox(1, 1)->GetText()) == "Beta Two" && UiN(graph->getBox(1, 3)->GetText()) == "Beta Four", "box texts");
        CHECK(UiN(graph->getBox(2, 0)->GetText()).empty() && !graph->getBox(2, 0)->IsEnabled() && !graph->getBox(3, 3)->IsEnabled(), "boxes with no skill are empty and disabled");
        CHECK(sm.getSkill("g_b4")->getNextSkillBoxes().empty() && graph->getBox(1, 3)->IsEnabled(), "the last box of a discipline");
        CHECK(graph->getBox(0, 0)->IsEnabled() && graph->getBox(0, 1)->IsEnabled(), "boxes with a skill are enabled");
        // a skill whose experience is in: the bar is complete (green, full height); one that is in progress shows its fraction
        {
            UIPage *bar0 = graph->getBar(0, 0);
            CHECK(bar0->IsVisible(), "the experience bar of g_a1 is shown");
            UIWidget *fill = dynamic_cast<UIWidget *>(bar0->GetObjectFromPath("fill"));
            CHECK(fill != nullptr && fill->GetHeight() == 20, "45 of 40 experience: the bar is full (%d)", fill ? fill->GetHeight() : -1);
            // g_a2 needs g_a1 first: its prerequisites are not owned, so no bar
            CHECK(!graph->getBar(0, 1)->IsVisible(), "no bar while the prerequisites are missing");
        }
        // owning g_a1 turns its box into the 'acquired' style and shows the next box's bar: 45 of 80 -> trunc(20 * 45 / 80) = 11
        game.skills.insert(sm.getSkill("g_a1"));
        graph->onSelectedProfessionChanged("prof_g");
        {
            UIWidget *fill = dynamic_cast<UIWidget *>(graph->getBar(0, 1)->GetObjectFromPath("fill"));
            CHECK(graph->getBar(0, 1)->IsVisible() && fill && fill->GetHeight() == 11, "g_a2 shows 11 of 20 pixels (%d)", fill ? fill->GetHeight() : -1);
            CHECK(!graph->getBar(0, 0)->IsVisible(), "an acquired box has no bar");
        }
        // selecting a skill presses its box
        graph->onSelectedSkillChanged("g_a3");
        CHECK(graph->getBox(0, 2)->IsToggleDown() && !graph->getBox(0, 1)->IsToggleDown(), "the selected skill's box is down");
        // the text before the novice box and after the master box: prof_h's novice needs prof_g's master
        {
            graph->onSelectedProfessionChanged("prof_g");
            CHECK(graph->getTextNext(0)->IsVisible() && graph->getTextNext(0)->GetName() == "prof_h" && UiN(graph->getTextNext(0)->GetLocalText()) == "To: Prof H", "the profession after the master box: [%s]",
                  UiN(graph->getTextNext(0)->GetLocalText()).c_str());
            CHECK(!graph->getTextNext(1)->IsVisible() && !graph->getTextPrev(0)->IsVisible(), "no second next text, no previous text for prof_g");
            graph->onSelectedProfessionChanged("prof_h");     // a profession of the same graph type: the boxes are cleared, prev text names prof_g
            CHECK(graph->getTextPrev(0)->IsVisible() && graph->getTextPrev(0)->GetName() == "prof_g" && UiN(graph->getTextPrev(0)->GetLocalText()) == "To: Prof G", "the profession before the novice box: [%s]",
                  UiN(graph->getTextPrev(0)->GetLocalText()).c_str());
        }
        // another graph type is ignored
        {
            const std::string before = UiN(graph->getBox(0, 0)->GetText());
            graph->onSelectedProfessionChanged("prof_a");     // not in this table: nothing happens
            CHECK(UiN(graph->getBox(0, 0)->GetText()) == before, "an unknown profession changes nothing");
        }
        // OnButtonPressed selects the skill
        {
            graph->onSelectedProfessionChanged("prof_g");
            graph->OnButtonPressed(graph->getBox(1, 1));
            CHECK(CuiSkillManager::getSelectedSkill() == "g_b2", "pressing a box selects its skill: [%s]", CuiSkillManager::getSelectedSkill().c_str());
        }
        graph->release();

        // ---- the profession page with its five graphs -------------------------------------------------------------------------------------------------------------
        {
            const std::string doc = "<Page Name='top'>" + CharTest::professionPageXml("prof") + "</Page>";
            UIPage *profPage = loadPage(doc, "prof");
            CHECK(profPage != nullptr, "profession page loads");
            if (profPage)
            {
                SwgCuiSkills2Profession *prof = new SwgCuiSkills2Profession(*profPage);
                prof->fetch();
                static_cast<TestTable *>(prof->getTableSkillMods())->model = makeModel();
                static_cast<TestTable *>(prof->getTableCommands())->model = makeModel();
                CHECK(prof->getGraph(1) && prof->getGraph(5) && prof->getGraph(4)->getGraphType() == 4, "five graphs");
                CHECK(prof->getGraphType() == 4, "the profession page starts on the 4x4 graph (mov [esi+0xf0], 4): %d", prof->getGraphType());
                prof->activate(nullptr);
                CuiSkillManager::setSelectedProfession(std::string("prof_g"));
                CHECK(prof->getGraphType() == 4 && prof->getGraph(4)->isActive(), "selecting a profession shows the graph of its type");
                CuiSkillManager::setSelectedProfession(std::string());
                CHECK(prof->getGraphType() == 0 && !prof->getGraph(4)->isActive(), "clearing the profession closes the graph");
                CuiSkillManager::setSelectedProfession(std::string("prof_g"));
                CuiSkillManager::setSelectedSkill(std::string("g_a3"));
                CHECK(UiN(dynamic_cast<UIText *>(profPage->GetObjectFromPath("textSkillName"))->GetLocalText()) == "Alpha Three", "skill name text");
                // the skill point bars: 40 of 250 points are in use, the page of the bars is 100 pixels wide
                // remaining = 210 -> ratio 0.84 -> trunc(100 * 0.84f) (the parent of the page is 100 wide): the page sizes in the doc are 100,10 for all three
                UIText *points = dynamic_cast<UIText *>(profPage->GetObjectFromPath("textSkillPoints"));
                CHECK(UiN(points->GetLocalText()) == "210/250", "points text [%s]", UiN(points->GetLocalText()).c_str());
                CHECK(profPage->GetObjectFromPath("textAcquire") != nullptr && dynamic_cast<UIText *>(profPage->GetObjectFromPath("textAcquire"))->IsVisible(), "acquire text is shown for a skill the player does not own");
                {
                    UIWidget *cost = dynamic_cast<UIWidget *>(profPage->GetObjectFromPath("pageLearningCost"));
                    CHECK(cost && cost->IsEnabled(), "a skill with an experience requirement shows the cost bar");
                    CuiSkillManager::setSelectedSkill(std::string("g_free"));
                    UIText *expRequired = dynamic_cast<UIText *>(profPage->GetObjectFromPath("textExpRequired"));
                    CHECK(dynamic_cast<UIText *>(profPage->GetObjectFromPath("textAcquire"))->IsVisible() && expRequired && !expRequired->IsVisible() && cost && !cost->IsEnabled(),
                          "a skill without an experience requirement: acquire text, no requirement text and no cost bar (je)");
                    // the commands table is sorted on column 1, the localized names: the rows are appended
                    // in the order of the skill's (sorted) command list, acmd ("Zulu command") before zcmd ("Alpha command"); neither command is in the command
                    // table, so both icon cells of column 0 are empty and a sort on column 0 would keep acmd first
                    {
                        const std::vector<std::string> &provided = sm.getSkill("g_free")->getCommandsProvided();
                        CHECK(provided.size() == 2 && provided[0] == "acmd" && provided[1] == "zcmd", "g_free provides acmd, zcmd in this order (SkillObject sorts its commands)");
                        UITableModelDefault *cmds = static_cast<TestTable *>(prof->getTableCommands())->model;
                        UIString s0, s1, icon;
                        CHECK(cmds && cmds->GetRowCount() == 2, "two command rows");
                        if (cmds && cmds->GetRowCount() == 2)
                        {
                            CHECK(UiN(cellText(*cmds, 0, 1, s0)) == "Alpha command" && UiN(cellText(*cmds, 1, 1, s1)) == "Zulu command",
                                  "the command rows are sorted on the localized names: [%s] [%s]", UiN(s0).c_str(), UiN(s1).c_str());
                            CHECK(cellText(*cmds, 0, 0, icon).empty(), "a command missing from the command table has no icon");
                        }
                    }
                    CuiSkillManager::setSelectedSkill(std::string("g_a3"));
                }
                game.skills.insert(sm.getSkill("g_a3"));
                CuiSkillManager::setSelectedSkill(std::string());
                CuiSkillManager::setSelectedSkill(std::string("g_a3"));
                CHECK(dynamic_cast<UIText *>(profPage->GetObjectFromPath("textSurrender"))->IsVisible() && dynamic_cast<UIButton *>(profPage->GetObjectFromPath("buttonSurrender"))->IsEnabled(),
                      "an owned skill can be surrendered");
                prof->deactivate();
                prof->release();
            }
        }

        // ---- the skills window: the tab pane switches the profession list between 'owned' and 'all' ------------------------------------------------------------------------
        {
            const std::string doc = "<Page Name='top'><Page Name='skills' Size='700,500'><Data Name='CodeData' pageProfessionList='pageList' pageMyStats='pageStats' pageProfession='pageProf' tabs='tabs'/>"
                                    "<Page Name='pageList'><Data Name='CodeData' tree='tree' iconPathMyProfession='/icons.mine'/><TreeView Name='tree'/></Page>"
                                    "<Page Name='pageStats'><Data Name='CodeData' tableMods='mods' tableExp='exp' tableCerts='certs' checkExpMonitor='check'/><Table Name='mods'/><Table Name='exp'/><Table Name='certs'/><Checkbox Name='check'/></Page>"
                                    + CharTest::professionPageXml("pageProf") + "<TabbedPane Name='tabs'/></Page></Page>";
            UIPage *skillsPage = loadPage(doc, "skills");
            CHECK(skillsPage != nullptr, "skills window page loads");
            if (skillsPage)
            {
                SwgCuiSkills2 *window = new SwgCuiSkills2(*skillsPage);
                window->fetch();
                CHECK(window->isCloseable() && window->isCloseDeactivates(), "states");
                CHECK(window->getProfessionList() && window->getMyStats() && window->getProfession() && window->getTabs(), "the three pages and the tab pane");
                TestTree *tree = static_cast<TestTree *>(window->getProfessionList()->getTree());
                tree->container = new UIDataSourceContainer;
                tree->container->Attach(nullptr);
                static_cast<TestTable *>(window->getMyStats()->getTableMods())->model = makeModel();
                static_cast<TestTable *>(window->getMyStats()->getTableExp())->model = makeModel();
                static_cast<TestTable *>(window->getMyStats()->getTableCerts())->model = makeModel();
                static_cast<TestTable *>(window->getProfession()->getTableSkillMods())->model = makeModel();
                static_cast<TestTable *>(window->getProfession()->getTableCommands())->model = makeModel();
                // two tabs
                UIDataSource *tabsData = new UIDataSource;
                tabsData->Attach(nullptr);
                for (int i = 0; i < 2; ++i)
                {
                    UIData *tab = new UIData;
                    tab->SetName(i == 0 ? "tab0" : "tab1");
                    tabsData->AddChild(tab);
                }
                window->getTabs()->SetDataSource(tabsData);
                game.skills.clear();
                game.skillOrder.clear();
                window->activate(nullptr);
                // the first tab shows the my-stats page, the profession page stays up
                CHECK(window->isActive() && window->getProfessionList()->isActive() && window->getProfession()->isActive() && window->getMyStats()->isActive(),
                      "activation: list and profession page up, the first tab brings up the stats page");
                CHECK(window->getTabs()->GetActiveTab() == 0 && window->getProfessionList()->isOwnedOnly() && tree->container->GetChildCount() == 0, "first tab: the owned professions (none)");
                window->getTabs()->SetActiveTab(1);
                CHECK(!window->getProfessionList()->isOwnedOnly() && !window->getMyStats()->isActive() && window->getProfession()->isActive() && tree->container->GetChildCount() == 2,
                      "other tab: every profession, the stats page hides, the profession page stays (%d)", static_cast<int>(tree->container->GetChildCount()));
                window->getTabs()->SetActiveTab(0);
                CHECK(window->getProfessionList()->isOwnedOnly() && window->getMyStats()->isActive() && window->getProfession()->isActive(), "back to the first tab");
                window->deactivate();
                CHECK(!window->getProfessionList()->isActive() && !window->getProfession()->isActive() && !window->getMyStats()->isActive(), "deactivation takes the three pages down");
                window->release();
            }
        }
        SwgCuiCharacterHost::setHost(nullptr);
        CuiManagersHost::setHost(nullptr);
        CuiSkillManager::remove();
    }

}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();
    PerThreadData::threadInstall();
    FoundationDebug::setFatalHook([](const char *t) { std::printf("FATAL: %s\n", t); });
    FoundationDebug::setReportSink(&nm::warnSink);
    testStringIds();
    testUtil();
    testDeleteSkillConfirmation();
    testCharacterSheet();
    testCharacterSheetShowOnAnswer();
    testExpMonitor();
    testSurrenderReachesServer();
    testMyStatsAndLists();
    testGraphAndProfession();
    std::printf("%d checks, %d failures\n", nm::checks(), nm::failures());
    return nm::failures() ? 1 : 0;
}
