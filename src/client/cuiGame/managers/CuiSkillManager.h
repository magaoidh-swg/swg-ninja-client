// CuiSkillManager.h -- the user interface's view of the skill system: localized skill / experience / command / modifier names and descriptions, the selected skill and
// profession, the experience monitor skills, "you qualify for a new skill" notifications, surrendering a skill, and the skill data self test.
//
#ifndef SWG_CLIENT_CUIGAME_MANAGERS_CUISKILLMANAGER_H
#define SWG_CLIENT_CUIGAME_MANAGERS_CUISKILLMANAGER_H

#include "Unicode.h"

#include <string>
#include <utility>
#include <vector>

class CreatureObject;
class PlayerObject;
class SkillObject;

class CuiSkillManager
{
public:
    typedef std::vector<Unicode::String> StringVector;

    struct Messages
    {
        struct SelectedSkillChanged { typedef std::string Payload; };
        struct SelectedProfessionChanged { typedef std::string Payload; };
        struct ExpMonitorSkillChanged { typedef std::pair<int, std::string> Payload; };
    };

    struct StringTables
    {
        struct Skill { static const std::string names, descs, titles, categoryNames; };             // skl_n skl_d skl_t skl_cat_n
        struct SkillMod { static const std::string names, descs; };                                  // stat_n stat_d
        struct Exp { static const std::string names, descs; };                                       // exp_n exp_d
        struct Cmd { static const std::string names, descs; };                                       // cmd_n cmd_d
        struct Stats { static const std::string names, descs; };                                     // stat_n stat_d
    };

    static const int cs_expMonitorSkillCount = 10;                                                  // the table: 10 strings (stride 0xC)

    static void install();
    static void remove();
    static bool isInstalled();

    static void updateExperience(bool showMessage);

    static bool localizeSkillName(const std::string &skill, Unicode::String &str);
    static bool localizeSkillDescription(const std::string &skill, Unicode::String &str);
    static bool localizeSkillTitle(const std::string &title, Unicode::String &str);
    static bool localizeSkillName(const SkillObject &skill, Unicode::String &str);
    static bool localizeSkillDescription(const SkillObject &skill, Unicode::String &str);
    static bool localizeExpName(const std::string &expName, Unicode::String &str);
    static bool localizeExpDescription(const std::string &expName, Unicode::String &str);
    static bool localizeCmdName(const std::string &cmdName, Unicode::String &str);
    static bool localizeCmdDescription(const std::string &cmdName, Unicode::String &str);
    static bool localizeSkillModName(const std::string &skillModName, Unicode::String &str);
    static bool localizeSkillModDesc(const std::string &skillModName, Unicode::String &str);

    static void formatSkillExpDescription(const SkillObject &skill, Unicode::String &str, bool showPlayerInfo, bool useLineBreak);
    static void formatSkillExpDescriptions(const SkillObject &skill, StringVector &sv, bool showPlayerInfo, bool useLineBreak);
    static void formatSkillPointsDescription(const SkillObject &skill, Unicode::String &str, bool surrender);

    static void setSelectedSkill(const std::string &skillName);
    static void setSelectedSkill(const SkillObject *skill);
    static const std::string &getSelectedSkill();
    static const SkillObject *getSelectedSkillObject();
    static void setSelectedProfession(const std::string &skillName);
    static void setSelectedProfession(const SkillObject *skill);
    static const std::string &getSelectedProfession();

    static void setExpMonitorSkill(int index, const std::string &skillName);
    static const std::string &getExpMonitorSkill(int index);                                         // table (the empty string for an index out of range)
    static const SkillObject *getExpMonitorSkillObject(int index);

    static void surrenderSkill(const std::string &skillName, bool noConfirm);
    static void surrenderSelectedSkill(bool noConfirm);

    static const std::vector<const SkillObject *> &getAcquirableSkills();
    static bool arePrerequisiteSkillsOwned(const SkillObject &skill);                               // public: the skills screens call it too
    static void getSkillsRequiring(const SkillObject *skill, std::vector<const SkillObject *> &out);

    static void testSkillSystem(bool verbose);

    // the callbacks of MyCallback
    static void onSkillsChanged(const CreatureObject &creature);
    static void onExperienceChanged(const PlayerObject &player);
    static void onPlayerSetup(const CreatureObject &creature);
    static void onDeleteSkillConfirmation(const std::string &skillName);

    // the skills a notification was already sent for in this session
    static const std::vector<const SkillObject *> &getNotifiedSkillsForTest();
    static void resetForTest();

    // not part of this package: the jedi state eligibility test used by getAcquirableSkills
    static bool isJediStateEligible(int playerState, unsigned required);
};

#endif
