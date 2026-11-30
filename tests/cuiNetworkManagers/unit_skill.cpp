// unit_skill.cpp -- CuiSkillManager.
#include "NmTestSupport.h"

#include "SyntheticTables.h"      // tests/gameData: skill tables

#include "CreatureObject.h"
#include "Crc.h"
#include "CuiSkillManager.h"
#include "CuiStringVariablesManager.h"
#include "CuiSystemMessageManager.h"
#include "DataTableManager.h"
#include "IffSource.h"
#include "LocalMachineOptionManager.h"
#include "SkillManager.h"
#include "SkillObject.h"
#include "Transceiver.h"

#include <algorithm>

namespace nm
{
    namespace
    {
        template <typename Msg>
        struct Sink
        {
            MessageDispatch::Callback callback;
            std::vector<typename Msg::Payload> got;
            Sink() { callback.connect(*this, &Sink::on, static_cast<Msg *>(nullptr)); }
            void on(const typename Msg::Payload &p) { got.push_back(p); }
        };

        struct SystemSink
        {
            MessageDispatch::Callback callback;
            std::vector<UStr> got;
            SystemSink() { callback.connect(*this, &SystemSink::on, static_cast<CuiSystemMessageManager::Messages::Received *>(nullptr)); }
            void on(const CuiSystemMessageManagerData &d) { got.push_back(d.msg); }
        };

        const CreatureObject &fakeCreature()
        {
            alignas(16) static char storage[64];
            return *reinterpret_cast<const CreatureObject *>(storage);   // only its address is used (TestHost::isPlayer ignores it)
        }
        const PlayerObject &fakePlayerObject()
        {
            alignas(16) static char storage[64];
            return *reinterpret_cast<const PlayerObject *>(storage);
        }
    }

    void testSkill()
    {
        std::printf("-- CuiSkillManager\n");
        std::map<std::string, std::map<std::string, std::string> > tables;
        tables["ui_skl"]["qualify"] = "You qualify for: ";
        tables["ui_skl"]["acquire_exp_prose"] = "%TU needs %DI";
        tables["ui_skl"]["exp_prose"] = "have %DI";
        tables["ui_skl"]["err_surrender_deps"] = "Cannot surrender: depends on";
        tables["ui_skl"]["acquire_skill_points_prose"] = "costs %DI points";
        tables["ui_skl"]["surrender_prose"] = "returns %DI points";
        tables["skl_n"]["alpha"] = "Alpha Skill";
        tables["skl_n"]["beta"] = "Beta Skill";
        tables["skl_d"]["alpha"] = "Alpha description";
        tables["skl_t"]["alpha"] = "Alpha title";
        tables["exp_n"]["combat"] = "Combat";
        tables["exp_d"]["combat"] = "Combat experience";
        tables["cmd_n"]["aa"] = "Command aa";
        tables["cmd_d"]["aa"] = "Command aa description";
        tables["stat_n"]["agility"] = "Agility";
        tables["stat_d"]["agility"] = "Agility description";
        installLocalization(tables);

        // ---- the localize functions -----------------------------------------------------------------------------------------------------------------------
        UStr out = W("junk");
        CHECK(CuiSkillManager::localizeSkillName(std::string("alpha"), out) && out == W("Alpha Skill"), "skill name (skl_n)");
        CHECK(CuiSkillManager::localizeSkillDescription(std::string("alpha"), out) && out == W("Alpha description"), "skill description (skl_d)");
        CHECK(CuiSkillManager::localizeSkillTitle("alpha", out) && out == W("Alpha title"), "skill title (skl_t)");
        out = W("junk");
        CHECK(!CuiSkillManager::localizeSkillTitle("", out) && out.empty(), "an empty title clears the output and fails");
        CHECK(CuiSkillManager::localizeExpName("combat", out) && out == W("Combat"), "exp name");
        CHECK(CuiSkillManager::localizeExpDescription("combat", out) && out == W("Combat experience"), "exp description");
        CHECK(CuiSkillManager::localizeCmdName("aa", out) && out == W("Command aa"), "cmd name");
        CHECK(CuiSkillManager::localizeCmdDescription("aa", out) && out == W("Command aa description"), "cmd description");
        CHECK(CuiSkillManager::localizeSkillModName("agility", out) && out == W("Agility"), "skill mod name (stat_n)");
        CHECK(CuiSkillManager::localizeSkillModDesc("agility", out) && out == W("Agility description"), "skill mod description (stat_d)");
        CHECK(!CuiSkillManager::localizeSkillName(std::string("missing"), out), "a missing entry fails");
        CHECK(CuiSkillManager::StringTables::Skill::names == "skl_n" && CuiSkillManager::StringTables::Skill::descs == "skl_d" && CuiSkillManager::StringTables::Skill::titles == "skl_t" &&
                  CuiSkillManager::StringTables::Skill::categoryNames == "skl_cat_n" && CuiSkillManager::StringTables::Exp::names == "exp_n" &&
                  CuiSkillManager::StringTables::Exp::descs == "exp_d" && CuiSkillManager::StringTables::Cmd::names == "cmd_n" && CuiSkillManager::StringTables::Cmd::descs == "cmd_d" &&
                  CuiSkillManager::StringTables::Stats::names == "stat_n" && CuiSkillManager::StringTables::Stats::descs == "stat_d" &&
                  CuiSkillManager::StringTables::SkillMod::names == "stat_n" && CuiSkillManager::StringTables::SkillMod::descs == "stat_d",
              "string table names");

        // ---- the skill data --------------------------------------------------------------------------------------------------------------------------------
        LayeredProvider prov;
        SyntheticTables::addSkillTables(prov.files);
        if (SkillManager::isInstalled())
            SkillManager::remove();
        nm::resetDataTables();
        IffSource::setProvider(&prov);
        SkillManager::install();
        SkillManager &sm = SkillManager::getInstance();
        const SkillObject *alpha = sm.getSkill("alpha");
        const SkillObject *beta = sm.getSkill("beta");
        const SkillObject *gamma = sm.getSkill("gamma");
        const SkillObject *delta = sm.getSkill("delta");
        const SkillObject *root = sm.getSkill("skill_system_root");
        CHECK(alpha && beta && gamma && delta && root, "synthetic skills load");
        if (!(alpha && beta && gamma && delta && root))
            return;

        TestHost host;
        CuiManagersHost::setHost(&host);
        if (!CurrentUserOptionManager::isInstalled())
            CurrentUserOptionManager::install();
        if (!LocalMachineOptionManager::isInstalled())
            LocalMachineOptionManager::install();
        CuiSkillManager::resetForTest();
        CuiSkillManager::install();
        CHECK(CuiSkillManager::isInstalled(), "installed");

        // ---- the selections ------------------------------------------------------------------------------------------------------------------------------------
        Sink<CuiSkillManager::Messages::SelectedSkillChanged> selSkill;
        Sink<CuiSkillManager::Messages::SelectedProfessionChanged> selProf;
        Sink<CuiSkillManager::Messages::ExpMonitorSkillChanged> expMon;
        warnings().clear();
        CuiSkillManager::setSelectedSkill(std::string("nosuch"));
        CHECK(selSkill.got.empty() && CuiSkillManager::getSelectedSkill().empty() && warned("CuiSkillManager no such skill [nosuch]"), "an unknown skill is refused with a warning");
        CuiSkillManager::setSelectedSkill(std::string("alpha"));
        CHECK(selSkill.got.size() == 1 && selSkill.got[0] == "alpha" && CuiSkillManager::getSelectedSkill() == "alpha" && CuiSkillManager::getSelectedSkillObject() == alpha,
              "selecting emits the new name");
        CuiSkillManager::setSelectedSkill(std::string("alpha"));
        CHECK(selSkill.got.size() == 1, "the same selection emits nothing");
        CuiSkillManager::setSelectedSkill(static_cast<const SkillObject *>(nullptr));
        CHECK(selSkill.got.size() == 2 && selSkill.got[1].empty() && CuiSkillManager::getSelectedSkill().empty() && CuiSkillManager::getSelectedSkillObject() == nullptr,
              "a null skill clears the selection");
        CuiSkillManager::setSelectedSkill(beta);
        CHECK(selSkill.got.size() == 3 && selSkill.got[2] == "beta", "selecting by object");

        warnings().clear();
        CuiSkillManager::setSelectedProfession(std::string("nosuch"));
        CuiSkillManager::setSelectedProfession(std::string("beta"));
        CHECK(selProf.got.empty() && warned("CuiSkillManager no such profession [nosuch]") && warned("CuiSkillManager [beta] is not a profession"), "unknown / non profession refused");
        CuiSkillManager::setSelectedProfession(std::string("alpha"));
        CHECK(selProf.got.size() == 1 && selProf.got[0] == "alpha" && CuiSkillManager::getSelectedProfession() == "alpha", "profession selected");
        // the object overload selects and then ALWAYS clears (there is no else branch in the original)
        selProf.got.clear();
        CuiSkillManager::setSelectedProfession(alpha);
        CHECK(CuiSkillManager::getSelectedProfession().empty() && selProf.got.size() == 1 && selProf.got[0].empty(),
              "the same profession through the object: nothing new to select, then cleared: only the clearing emits");
        CuiSkillManager::setSelectedProfession(std::string("alpha"));
        selProf.got.clear();
        warnings().clear();
        CuiSkillManager::setSelectedProfession(beta);
        CHECK(warned("CuiSkillManager::setSelectedProfession Attempt to set non-profession.") && CuiSkillManager::getSelectedProfession().empty(),
              "a non profession object warns, then the selection is cleared");
        CHECK(selProf.got.size() == 1, "the clearing is emitted once");

        // ---- the exp monitor skills ------------------------------------------------------------------------------------------------------------------------------
        warnings().clear();
        CuiSkillManager::setExpMonitorSkill(10, "alpha");
        CuiSkillManager::setExpMonitorSkill(-1, "alpha");
        CHECK(expMon.got.empty(), "index out of range is ignored");
        CuiSkillManager::setExpMonitorSkill(3, "nosuch");
        CHECK(expMon.got.empty() && warned("CuiSkillManager no such skill [nosuch]"), "unknown skill refused");
        CuiSkillManager::setExpMonitorSkill(3, "gamma");
        CHECK(expMon.got.size() == 1 && expMon.got[0].first == 3 && expMon.got[0].second == "gamma" && CuiSkillManager::getExpMonitorSkill(3) == "gamma" &&
                  CuiSkillManager::getExpMonitorSkillObject(3) == gamma,
              "monitor skill set and emitted");
        CuiSkillManager::setExpMonitorSkill(3, "gamma");
        CHECK(expMon.got.size() == 1, "unchanged: no message");
        CuiSkillManager::setExpMonitorSkill(9, "");
        CHECK(expMon.got.size() == 1 && CuiSkillManager::getExpMonitorSkillObject(9) == nullptr && CuiSkillManager::getExpMonitorSkillObject(10) == nullptr &&
                  CuiSkillManager::getExpMonitorSkill(10).empty(),
              "empty unchanged / out of range accessors");
        CuiSkillManager::setExpMonitorSkill(3, "");
        CHECK(expMon.got.size() == 2 && expMon.got[1].first == 3 && expMon.got[1].second.empty(), "clearing is emitted");

        // ---- exp / points descriptions -----------------------------------------------------------------------------------------------------------------------------
        {
            host.playerCreature = true;
            host.experience["combat"] = 7;
            CuiSkillManager::StringVector sv;
            CuiSkillManager::formatSkillExpDescriptions(*alpha, sv, false, false);
            CHECK(sv.size() == 1 && sv[0] == W("Combat needs 10"), "exp requirement without player info: [%s]", sv.empty() ? "-" : N(sv[0]).c_str());
            sv.clear();
            CuiSkillManager::formatSkillExpDescriptions(*alpha, sv, true, false);
            CHECK(sv.size() == 1 && sv[0] == W("Combat needs 10  have 7"), "with player info, two spaces: [%s]", sv.empty() ? "-" : N(sv[0]).c_str());
            sv.clear();
            CuiSkillManager::formatSkillExpDescriptions(*alpha, sv, true, true);
            CHECK(sv.size() == 1 && sv[0] == W("Combat needs 10\nhave 7"), "with player info and a line break");
            host.experience.clear();
            sv.clear();
            CuiSkillManager::formatSkillExpDescriptions(*alpha, sv, true, true);
            CHECK(sv.size() == 1 && sv[0] == W("Combat needs 10\nhave 0"), "no experience of that type counts as 0");
            host.playerCreature = false;
            sv.clear();
            CuiSkillManager::formatSkillExpDescriptions(*alpha, sv, true, true);
            CHECK(sv.size() == 1 && sv[0] == W("Combat needs 10"), "without a player creature the player part is left out");
            sv.clear();
            CuiSkillManager::formatSkillExpDescriptions(*beta, sv, true, true);
            CHECK(sv.empty(), "no experience requirement: nothing");
            UStr text = W("keep");
            CuiSkillManager::formatSkillExpDescription(*beta, text, false, false);
            CHECK(text == W("keep"), "formatSkillExpDescription leaves the string alone without a requirement");
            CuiSkillManager::formatSkillExpDescription(*alpha, text, false, false);
            CHECK(text == W("Combat needs 10"), "formatSkillExpDescription takes the first line");
            CuiSkillManager::formatSkillPointsDescription(*alpha, text, false);
            CHECK(text == W("costs 7 points"), "points to acquire: [%s]", N(text).c_str());
            CuiSkillManager::formatSkillPointsDescription(*alpha, text, true);
            CHECK(text == W("returns 7 points"), "points returned by surrendering");
        }

        // the notification loop
        {
            SystemSink system;
            CuiSystemMessageManager::install();
            host.playerCreature = true;
            host.experience["combat"] = 10;
            host.commands.clear();
            host.log.clear();
            CuiSkillManager::updateExperience(true);
            // only alpha has an experience requirement (combat 10 <= 10); the root, gamma and delta have none and beta's cost 0 / cap 0 row loads none either:
            // the original skips every skill whose experience vector is empty (cmp esi,[edi+4] / je), so only alpha is announced
            CHECK(system.got.size() == 1, "only alpha qualifies: %d messages", static_cast<int>(system.got.size()));
            CHECK(system.got.size() == 1 && system.got[0] == W("You qualify for: Alpha Skill"), "the alpha message carries the localized skill name: [%s]",
                  system.got.empty() ? "-" : N(system.got[0]).c_str());
            CHECK(host.commands.size() == 1, "one command per message");
            const uint32_t hash = Crc::normalizeAndCalculate("clientQualifiedForSkill");
            bool commandsOk = true;
            for (size_t i = 0; i < host.commands.size(); ++i)
                commandsOk = commandsOk && !host.commands[i].byName && host.commands[i].hash == hash && host.commands[i].target == 0 && host.commands[i].params.empty();
            CHECK(commandsOk, "the command is clientQualifiedForSkill (crc 0x%08x) on no target with no parameters", hash);
            CHECK(std::count(host.log.begin(), host.log.end(), std::string("effect:qualify")) == 1, "the effect plays once");
            CHECK(host.settings.size() == 1 && host.settings["CuiSkillManager/NotificationMessageShownForSkill_alpha"] &&
                      !host.settings.count("CuiSkillManager/NotificationMessageShownForSkill_gamma") && !host.settings.count("CuiSkillManager/NotificationMessageShownForSkill_delta") &&
                      !host.settings.count("CuiSkillManager/NotificationMessageShownForSkill_skill_system_root") && !host.settings.count("CuiSkillManager/NotificationMessageShownForSkill_beta"),
                  "the shown flag is saved for alpha only");
            CHECK(CuiSkillManager::getNotifiedSkillsForTest().size() == 1 && CuiSkillManager::getNotifiedSkillsForTest()[0] == alpha, "alpha is on the notification list");

            system.got.clear();
            host.commands.clear();
            host.log.clear();
            CuiSkillManager::updateExperience(true);
            CHECK(system.got.empty() && host.commands.empty() && host.log.empty(), "a second run finds the flag set: no message, command or effect");
            CHECK(CuiSkillManager::getNotifiedSkillsForTest().size() == 2, "...but the list grows again (the original pushes before it looks at the flag)");

            // showMessage = false only saves the flags
            host.settings.clear();
            CuiSkillManager::updateExperience(false);
            CHECK(system.got.empty() && host.commands.empty() && host.log.empty() && host.settings.size() == 1, "without showMessage: flag saved, nothing shown");
            CHECK(CuiSkillManager::getNotifiedSkillsForTest().size() == 3, "showMessage = false still pushes");

            // not enough experience: nothing qualifies (the skills without a requirement never do)
            host.settings.clear();
            host.experience["combat"] = 9;
            CuiSkillManager::updateExperience(true);
            CHECK(system.got.empty() && host.settings.empty(), "exp 9 < 10: alpha does not qualify: %d", static_cast<int>(system.got.size()));
            host.experience.clear();
            system.got.clear();
            host.settings.clear();
            CuiSkillManager::updateExperience(true);
            CHECK(system.got.empty() && host.settings.empty(), "no experience entry at all: same");

            // owning alpha and gamma satisfies beta's prerequisites, but beta has no experience requirement: still nothing
            host.skills.insert(alpha);
            host.skills.insert(gamma);
            host.experience["combat"] = 10;
            system.got.clear();
            host.settings.clear();
            CuiSkillManager::updateExperience(true);
            CHECK(system.got.empty() && host.settings.empty() && CuiSkillManager::getNotifiedSkillsForTest().size() == 3,
                  "an owned skill is skipped and beta (prerequisites owned, no experience requirement) is not announced: %d", static_cast<int>(system.got.size()));

            // the callbacks
            host.skillOrder.clear();
            host.skillOrder.push_back(alpha);
            host.skillOrder.push_back(gamma);
            const size_t before = CuiSkillManager::getNotifiedSkillsForTest().size();
            host.isPlayerFlag = false;
            CuiSkillManager::onSkillsChanged(fakeCreature());
            CHECK(CuiSkillManager::getNotifiedSkillsForTest().size() == before, "a skills change of another creature is ignored");
            host.isPlayerFlag = true;
            CuiSkillManager::onSkillsChanged(fakeCreature());
            CHECK(before == 3 && CuiSkillManager::getNotifiedSkillsForTest().size() == 2,
                  "the player's skills are dropped from the notification list (the first alpha only; gamma is not on it): %d -> %d", static_cast<int>(before),
                  static_cast<int>(CuiSkillManager::getNotifiedSkillsForTest().size()));
            host.skills.clear();
            host.skillOrder.clear();
            host.settings.clear();
            system.got.clear();
            host.isPlayerObjectFlag = false;
            CuiSkillManager::onExperienceChanged(fakePlayerObject());
            CHECK(system.got.empty(), "an experience change of another player object is ignored");
            host.isPlayerObjectFlag = true;
            CuiSkillManager::onExperienceChanged(fakePlayerObject());
            CHECK(!system.got.empty(), "the player's experience change runs the notification loop");
            CuiSystemMessageManager::remove();
            host.skills.clear();
            host.skillOrder.clear();
            host.settings.clear();
            host.experience.clear();
        }

        // ---- surrendering -----------------------------------------------------------------------------------------------------------------------------------------------
        {
            host.log.clear();
            host.commands.clear();
            warnings().clear();
            CuiSkillManager::surrenderSkill("nosuch", true);
            CHECK(warned("Can't surrender no skill"), "unknown skill warns");
            host.playerCreature = false;
            CuiSkillManager::surrenderSkill("alpha", true);
            CHECK(host.log.empty() && host.commands.empty(), "no player creature: nothing");

            host.playerCreature = true;
            host.skills.insert(alpha);
            host.skills.insert(beta);
            host.skillOrder.clear();
            host.skillOrder.push_back(alpha);
            host.skillOrder.push_back(beta);
            CuiSkillManager::surrenderSkill("alpha", true);
            CHECK(host.log.size() == 1 && host.log[0] == "infobox:Cannot surrender: depends on\nBeta Skill" && host.commands.empty(),
                  "beta needs alpha: an info box lists it, nothing is sent: [%s]", host.log.empty() ? "-" : host.log[0].c_str());

            host.log.clear();
            CuiSkillManager::surrenderSkill("beta", true);
            CHECK(host.log.empty() && host.commands.size() == 1 && host.commands[0].byName && host.commands[0].name == "surrenderSkill" && host.commands[0].target == 0 &&
                      host.commands[0].params == W("beta"),
                  "no dependents: the surrenderSkill command with the skill name");
            host.commands.clear();
            host.offline = true;
            CuiSkillManager::surrenderSkill("beta", true);
            CHECK(host.commands.empty() && host.log.size() == 1 && host.log[0] == "offlineSurrender:beta", "offline mode surrenders locally");
            host.offline = false;
            host.log.clear();
            CuiSkillManager::setSelectedSkill(std::string("gamma"));
            CuiSkillManager::surrenderSkill("beta", false);
            CHECK(host.commands.empty() && host.log.size() == 1 && host.log[0] == "confirm:gamma", "without noConfirm the confirmation page gets the SELECTED skill (not the argument)");
            host.log.clear();
            CuiSkillManager::onDeleteSkillConfirmation("beta");
            CHECK(host.commands.size() == 1 && host.commands[0].name == "surrenderSkill", "the confirmation callback surrenders without asking again");

            host.commands.clear();
            CuiSkillManager::setSelectedSkill(std::string(""));
            warnings().clear();
            CuiSkillManager::surrenderSelectedSkill(true);
            CHECK(warned("Can't surrender no skill") && host.commands.empty(), "no selected skill");
            CuiSkillManager::setSelectedSkill(std::string("beta"));
            CuiSkillManager::surrenderSelectedSkill(true);
            CHECK(host.commands.size() == 1 && host.commands[0].params == W("beta"), "the selected skill is surrendered");
            host.commands.clear();
            host.skills.clear();
            host.skillOrder.clear();
        }

        // ---- queries -------------------------------------------------------------------------------------------------------------------------------------------------------
        {
            CHECK(CuiSkillManager::isJediStateEligible(0, 0) && CuiSkillManager::isJediStateEligible(4, 0), "requirement 0: always eligible");
            CHECK(!CuiSkillManager::isJediStateEligible(0, 1) && CuiSkillManager::isJediStateEligible(1, 1) && !CuiSkillManager::isJediStateEligible(1, 2) &&
                      CuiSkillManager::isJediStateEligible(1, 3),
                  "state 0 / 1");
            CHECK(CuiSkillManager::isJediStateEligible(2, 1) && !CuiSkillManager::isJediStateEligible(2, 4) && CuiSkillManager::isJediStateEligible(2, 3) && CuiSkillManager::isJediStateEligible(4, 7) &&
                      !CuiSkillManager::isJediStateEligible(4, 8) && CuiSkillManager::isJediStateEligible(8, 0xb) && !CuiSkillManager::isJediStateEligible(8, 4),
                  "state 2 / 4 / 8");
            warnings().clear();
            CHECK(!CuiSkillManager::isJediStateEligible(3, 1) && warned("Invalid state 3 found when checking skill eligibility"), "an invalid state warns");

            host.playerCreature = false;
            CHECK(CuiSkillManager::getAcquirableSkills().empty(), "no player: nothing acquirable");
            host.playerCreature = true;
            const std::vector<const SkillObject *> &acq = CuiSkillManager::getAcquirableSkills();
            CHECK(std::find(acq.begin(), acq.end(), gamma) != acq.end() && std::find(acq.begin(), acq.end(), delta) != acq.end() && std::find(acq.begin(), acq.end(), alpha) == acq.end() &&
                      std::find(acq.begin(), acq.end(), beta) == acq.end(),
                  "gamma and delta are acquirable; alpha is a profession, beta is god only");
            CHECK(std::is_sorted(acq.begin(), acq.end()), "sorted by pointer value");
            host.skills.insert(gamma);
            const std::vector<const SkillObject *> &acq2 = CuiSkillManager::getAcquirableSkills();
            CHECK(std::find(acq2.begin(), acq2.end(), gamma) == acq2.end() && std::find(acq2.begin(), acq2.end(), delta) != acq2.end(), "an owned skill is not acquirable");
            host.skills.clear();

            std::vector<const SkillObject *> requiring;
            CuiSkillManager::getSkillsRequiring(alpha, requiring);
            CHECK(requiring.size() == 1 && requiring[0] == beta, "only beta lists alpha as a prerequisite");
            requiring.clear();
            CuiSkillManager::getSkillsRequiring(delta, requiring);
            CHECK(requiring.empty(), "nobody needs delta");
        }

        // the notification loop: prerequisite skills, on a table where every candidate has an experience requirement
        {
            LayeredProvider provN;
            std::vector<std::vector<std::string> > rows;
            #define ROW(...) { std::string a[] = { __VA_ARGS__ }; rows.push_back(std::vector<std::string>(a, a + 23)); }
            //  NAME    PARENT GRAPH GOD TITLE PROF HID MONEY PTS CNT REQ          PRECL XPT       COST CAP  MISSIONS APPR SPECIES JEDI CMDS MODS GRANT REVOKE
            ROW("n_a",  "",    "1",  "0", "0",  "0", "0", "0",  "1", "0", "",          "",   "combat", "10", "20", "",     "0", "",     "0", "",  "",  "",   "")
            ROW("n_b",  "",    "1",  "0", "0",  "0", "0", "0",  "1", "2", "n_a,n_c",   "",   "combat", "5",  "20", "",     "0", "",     "0", "",  "",  "",   "")
            ROW("n_c",  "",    "1",  "0", "0",  "0", "0", "0",  "1", "0", "",          "",   "",       "0",  "0",  "",     "0", "",     "0", "",  "",  "",   "")
            #undef ROW
            provN.files["datatables/skill/skills.iff"] = SyntheticTables::skillTable(rows);
            if (SkillManager::isInstalled())
                SkillManager::remove();
            nm::resetDataTables();
            IffSource::setProvider(&provN);
            SkillManager::install();
            const SkillObject *na = SkillManager::getInstance().getSkill("n_a");
            const SkillObject *nb = SkillManager::getInstance().getSkill("n_b");
            const SkillObject *nc = SkillManager::getInstance().getSkill("n_c");
            CHECK(na && nb && nc && nb->getPrerequisiteSkills().size() == 2 && nc->getPrerequisiteExperienceVector().empty(), "notification table loads");

            SystemSink system;
            CuiSystemMessageManager::install();
            CuiSkillManager::resetForTest();
            host.playerCreature = true;
            host.skills.clear();
            host.settings.clear();
            host.experience.clear();
            host.experience["combat"] = 10;
            CuiSkillManager::updateExperience(true);
            CHECK(system.got.size() == 1 && host.settings.size() == 1 && host.settings.count("CuiSkillManager/NotificationMessageShownForSkill_n_a"),
                  "nothing owned: only n_a (n_b lacks its prerequisites, n_c has no experience requirement): %d", static_cast<int>(system.got.size()));

            host.skills.insert(na);
            host.settings.clear();
            system.got.clear();
            CuiSkillManager::updateExperience(true);
            CHECK(system.got.empty() && host.settings.empty(), "n_a owned: n_b still lacks n_c");

            host.skills.insert(nc);
            CuiSkillManager::updateExperience(true);
            CHECK(system.got.size() == 1 && host.settings.size() == 1 && host.settings.count("CuiSkillManager/NotificationMessageShownForSkill_n_b") &&
                      CuiSkillManager::getNotifiedSkillsForTest().size() == 2 && CuiSkillManager::getNotifiedSkillsForTest()[1] == nb,
                  "n_a and n_c owned: n_b qualifies");

            host.settings.clear();
            system.got.clear();
            host.experience["combat"] = 4;
            CuiSkillManager::updateExperience(true);
            CHECK(system.got.empty() && host.settings.empty(), "prerequisites owned but 4 < 5 experience: nothing");

            CuiSystemMessageManager::remove();
            CuiSkillManager::resetForTest();
            host.skills.clear();
            host.settings.clear();
            host.experience.clear();
        }

        // ---- the self test ----------------------------------------------------------------------------------------------------------------------------------------------
        {
            LayeredProvider prov2;
            std::vector<std::vector<std::string> > rows;
            #define ROW(...) { std::string a[] = { __VA_ARGS__ }; rows.push_back(std::vector<std::string>(a, a + 23)); }
            //  NAME     PARENT GRAPH GOD TITLE PROF HID MONEY PTS CNT REQ PRECL XPT       COST CAP MISSIONS APPR SPECIES JEDI CMDS  MODS                             GRANT  REVOKE
            ROW("leaf", "",    "1",  "0", "1",  "0", "0", "0",  "3", "0", "", "",  "combat", "10", "20", "",     "0", "",     "0", "aa", "private_hidden=0,agility=0", "gx",  "ry")
            ROW("leaf2", "",   "1",  "0", "0",  "0", "0", "0",  "3", "0", "", "",  "combat", "10", "20", "",     "0", "",     "0", "",   "",                           "",    "")
            ROW("leaf3", "",   "1",  "0", "0",  "0", "0", "0",  "3", "0", "", "",  "combat", "10", "20", "",     "0", "",     "0", "",   "",                           "Gx3", "RY3")
            #undef ROW
            prov2.files["datatables/skill/skills.iff"] = SyntheticTables::skillTable(rows);
            if (SkillManager::isInstalled())
            SkillManager::remove();
            nm::resetDataTables();
            IffSource::setProvider(&prov2);
            SkillManager::install();
            SkillManager::getInstance().getSkill("leaf");
            SkillManager::getInstance().getSkill("leaf2");
            SkillManager::getInstance().getSkill("leaf3");
            warnings().clear();
            host.log.clear();
            CuiSkillManager::testSkillSystem(false);
            CHECK(warned(" skill [leaf] modifier [private_hidden] has invalid value [0]") && warned(" skill [leaf] modifier [agility] has invalid value [0]"),
                  "modifiers with a value below 1 warn (also for private_ ones)");
            CHECK(warned("CuiSkillManager::testSkillSystem: skill [leaf] calls for invalid schematic granted group [gx]") &&
                      warned("CuiSkillManager::testSkillSystem: skill [leaf] calls for invalid schematic revoked group [ry]"),
                  "unknown schematic groups warn");
            CHECK(warned("CuiSkillManager::testSkillSystem: skill [leaf3] calls for invalid schematic granted group [gx3]") &&
                      warned("CuiSkillManager::testSkillSystem: skill [leaf3] calls for invalid schematic revoked group [ry3]"),
                  "the schematic group names are lowered before the lookup");
            CHECK(!warned("leaf2"), "a clean skill produces no warning");
            CHECK(host.log.empty(), "no command table: no icon test");
        }

        CuiSkillManager::remove();
        CHECK(!CuiSkillManager::isInstalled(), "removed");
        if (SkillManager::isInstalled())
            SkillManager::remove();
        nm::removeDataTables();
        CuiManagersHost::setHost(nullptr);
    }
}
