#include "CuiSkillManager.h"

#include "Command.h"
#include "CommandTable.h"
#include "CreatureObject.h"
#include "Crc.h"
#include "CrcStrings.h"
#include "CuiManagersHost.h"
#include "CuiStringIdsSkill.h"
#include "CuiStringVariablesManager.h"
#include "CuiSystemMessageManager.h"
#include "DraftSchematicGroupManager.h"
#include "DraftSchematicInfo.h"
#include "DraftSchematicManager.h"
#include "Fatal.h"
#include "LocalMachineOptionManager.h"
#include "ObjectTemplateList.h"
#include "SkillManager.h"
#include "SkillObject.h"
#include "StringId.h"
#include "Transceiver.h"
#include "UnicodeUtils.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace
{
    namespace Transceivers
    {
        MessageDispatch::Transceiver<const CuiSkillManager::Messages::SelectedSkillChanged::Payload &, CuiSkillManager::Messages::SelectedSkillChanged> selectedSkillChanged;
        MessageDispatch::Transceiver<const CuiSkillManager::Messages::SelectedProfessionChanged::Payload &, CuiSkillManager::Messages::SelectedProfessionChanged> selectedProfessionChanged;
        MessageDispatch::Transceiver<const CuiSkillManager::Messages::ExpMonitorSkillChanged::Payload &, CuiSkillManager::Messages::ExpMonitorSkillChanged> expMonitorSkillChanged;
    }

    bool s_installed = false;
    std::string s_selectedSkill;
    std::string s_selectedProfession;
    std::string s_expMonitorSkills[CuiSkillManager::cs_expMonitorSkillCount];
    char s_expMonitorOptionNames[CuiSkillManager::cs_expMonitorSkillCount][0x40]; // 10 x 0x40: "expMonitorSkill_%d"
    std::vector<const SkillObject *> s_notifiedSkills;
    std::vector<const SkillObject *> s_acquirableSkills;
    const std::string s_emptyString;

    const char *const cs_notificationPrefix = "NotificationMessageShownForSkill_";
    const char *const cs_settingsSection = "CuiSkillManager";
    const char *const cs_expMonitorFormat = "expMonitorSkill_%d";

    uint32_t clientQualifiedForSkillHash()
    {
        static const uint32_t hash = Crc::normalizeAndCalculate("clientQualifiedForSkill");   // static initialiser, string
        return hash;
    }

    // true when the player owns every prerequisite skill of the skill (a null prerequisite warns and is skipped)
    bool prerequisiteSkillsOwned(const SkillObject &skill)
    {
        CuiManagersHost &host = CuiManagersHost::get();
        if (!host.hasPlayerCreature())
            return false;
        const SkillObject::SkillVector &prereqs = skill.getPrerequisiteSkills();
        for (SkillObject::SkillVector::const_iterator i = prereqs.begin(); i != prereqs.end(); ++i)
        {
            if (*i == nullptr)
                Warning("SwgCuiExpMonitor null prereq for [%s]", skill.getSkillName().c_str());
            else if (!host.playerHasSkill(*i))
                return false;
        }
        return true;
    }

    // the schematic group test of testSkillSystem
    void testSchematicGroup(const std::string &group, const std::string &skillName, const std::string &groupType)
    {
        static DraftSchematicGroupManager::SchematicVector drafts;
        if (!DraftSchematicGroupManager::getSchematicsForGroup(group, drafts))
        {
            Warning("CuiSkillManager::testSkillSystem: skill [%s] calls for invalid schematic %s group [%s]", skillName.c_str(), groupType.c_str(), group.c_str());
            return;
        }

        static Unicode::String header, desc, attribs;
        static std::string modifiedDraftName;
        for (DraftSchematicGroupManager::SchematicVector::const_iterator dit = drafts.begin(); dit != drafts.end(); ++dit)
        {
            const std::pair<uint32_t, uint32_t> &draftCrc = *dit;
            const ObjectTemplateList::ConstCharCrcString sharedName = ObjectTemplateList::lookUp(draftCrc.second);
            if (sharedName.isEmpty())
                Warning("CuiSkillManager::testSkillSystem: skill [%s] schematic %s group [%s] [%ld] unable to lookup template name", skillName.c_str(), groupType.c_str(), group.c_str(),
                        static_cast<long>(draftCrc.first));

            const DraftSchematicInfo *const dsi = DraftSchematicManager::cacheDraftSchematic(draftCrc);
            if (!dsi)
                Warning("CuiSkillManager::testSkillSystem: unable to find draft schematic [%lu] for %s group [%s] on skill [%s]", static_cast<unsigned long>(draftCrc.first),
                        groupType.c_str(), group.c_str(), skillName.c_str());
            else
            {
                header.clear();
                desc.clear();
                attribs.clear();
                CuiManagersHost::get().formatDraftSchematicDescription(*dsi);
            }
        }
    }
}

// the string table names (static std::string initialisers)
const std::string CuiSkillManager::StringTables::Skill::names("skl_n");
const std::string CuiSkillManager::StringTables::Skill::descs("skl_d");
const std::string CuiSkillManager::StringTables::Skill::titles("skl_t");
const std::string CuiSkillManager::StringTables::Skill::categoryNames("skl_cat_n");
const std::string CuiSkillManager::StringTables::SkillMod::names("stat_n");
const std::string CuiSkillManager::StringTables::SkillMod::descs("stat_d");
const std::string CuiSkillManager::StringTables::Exp::names("exp_n");
const std::string CuiSkillManager::StringTables::Exp::descs("exp_d");
const std::string CuiSkillManager::StringTables::Cmd::names("cmd_n");
const std::string CuiSkillManager::StringTables::Cmd::descs("cmd_d");
const std::string CuiSkillManager::StringTables::Stats::names("stat_n");
const std::string CuiSkillManager::StringTables::Stats::descs("stat_d");

// ---- install / remove -----------------------------------------------------------------------------------------------------------------------------------------------
namespace
{
    // the OwnedTransceivers of MyCallback: only the two CreatureObject messages have a Transceiver in the reconstruction
    class MyCallback : public MessageDispatch::Callback
    {
    public:
        MyCallback() : MessageDispatch::Callback()
        {
            connect(*this, &MyCallback::skillsChanged, static_cast<CreatureObject::Messages::SkillsChanged *>(nullptr));
            connect(*this, &MyCallback::playerSetup, static_cast<CreatureObject::Messages::PlayerSetup *>(nullptr));
        }
        void skillsChanged(const CreatureObject &creature) { CuiSkillManager::onSkillsChanged(creature); }
        void playerSetup(const CreatureObject &creature) { CuiSkillManager::onPlayerSetup(creature); }
    };

    MyCallback *s_callback = nullptr;
}

void CuiSkillManager::install()
{
    s_installed = true;
    s_notifiedSkills.clear();
    s_callback = new MyCallback;
    for (int i = 0; i < cs_expMonitorSkillCount; ++i)
    {
        std::snprintf(s_expMonitorOptionNames[i], sizeof(s_expMonitorOptionNames[i]), cs_expMonitorFormat, i);
        CurrentUserOptionManager::registerOption(s_expMonitorSkills[i], cs_settingsSection, s_expMonitorOptionNames[i]);
    }
}

void CuiSkillManager::remove()
{
    s_installed = false;
    s_notifiedSkills.clear();
    delete s_callback;
    s_callback = nullptr;
}

bool CuiSkillManager::isInstalled() { return s_installed; }

void CuiSkillManager::resetForTest()
{
    s_selectedSkill.clear();
    s_selectedProfession.clear();
    for (int i = 0; i < cs_expMonitorSkillCount; ++i)
        s_expMonitorSkills[i].clear();
    s_notifiedSkills.clear();
    s_acquirableSkills.clear();
}

const std::vector<const SkillObject *> &CuiSkillManager::getNotifiedSkillsForTest() { return s_notifiedSkills; }

// ---- callbacks ----------------------------------------------------------------------------------------------------------------------------------------------------
// drops the skills the player owns from the list of skills a notification is pending for
static void removeAcquiredSkillsFromNotified()
{
    CuiManagersHost &host = CuiManagersHost::get();
    if (!host.hasPlayerCreature())
        return;
    std::vector<const SkillObject *> owned;
    host.getPlayerSkills(owned);
    for (std::vector<const SkillObject *>::const_iterator i = owned.begin(); i != owned.end(); ++i)
    {
        const SkillObject *const skill = *i;
        if (skill)
        {
            std::vector<const SkillObject *>::iterator f = std::find(s_notifiedSkills.begin(), s_notifiedSkills.end(), skill);
            if (f != s_notifiedSkills.end())
                s_notifiedSkills.erase(f);
        }
    }
}

void CuiSkillManager::onSkillsChanged(const CreatureObject &creature)
{
    if (CuiManagersHost::get().isPlayer(&creature))
        removeAcquiredSkillsFromNotified();
}

void CuiSkillManager::onExperienceChanged(const PlayerObject &player)
{
    if (CuiManagersHost::get().isPlayerObject(&player))
        updateExperience(true);
}

void CuiSkillManager::onPlayerSetup(const CreatureObject &creature)
{
    if (CuiManagersHost::get().isPlayer(&creature))
    {
        if (CuiManagersHost::get().hasPlayerCreature())
            removeAcquiredSkillsFromNotified();
    }
}

void CuiSkillManager::onDeleteSkillConfirmation(const std::string &skillName) { surrenderSkill(skillName, true); }

// ---- the notification loop -----------------------------------------------------------------------------------------------------------------------------------------
void CuiSkillManager::updateExperience(bool showMessage)
{
    CuiManagersHost &host = CuiManagersHost::get();
    if (!host.hasPlayerCreature())
        return;

    bool anyNewSkill = false;

    const std::unordered_map<std::string, SkillObject *> &skills = SkillManager::getInstance().getSkillMap();
    for (std::unordered_map<std::string, SkillObject *>::const_iterator it = skills.begin(); it != skills.end(); ++it)
    {
        const SkillObject *const skill = it->second;
        if (host.playerHasSkill(skill))
            continue;

        // every experience requirement must be met ...
        bool qualifies = true;
        const SkillObject::ExperienceVector &requirements = skill->getPrerequisiteExperienceVector();
        if (requirements.empty())                                                                            // cmp esi,[edi+4] / je: a skill without an
            continue;                                                                                        // experience requirement is never announced
        for (SkillObject::ExperienceVector::const_iterator r = requirements.begin(); r != requirements.end(); ++r)
        {
            int have = 0;
            if (!host.getPlayerExperience(r->first, have) || have < r->second.first)
            {
                qualifies = false;
                break;
            }
        }
        if (!qualifies)
            continue;

        // ... and so must every prerequisite skill
        const SkillObject::SkillVector &prereqs = skill->getPrerequisiteSkills();
        for (SkillObject::SkillVector::const_iterator p = prereqs.begin(); p != prereqs.end(); ++p)
        {
            if (!host.playerHasSkill(*p))
            {
                qualifies = false;
                break;
            }
        }
        if (!qualifies)
            continue;

        const std::string skillName = skill->getSkillName();
        s_notifiedSkills.push_back(skill);                                                                  // insert at the end

        const std::string key = std::string(cs_notificationPrefix) + skillName;
        bool alreadyShown = false;
        host.loadBoolSetting(cs_settingsSection, key, alreadyShown);
        if (!alreadyShown)
        {
            anyNewSkill = true;
            if (showMessage)
            {
                Unicode::String text = CuiStringIdsSkill::qualify().localize();
                Unicode::String localizedName;
                localizeSkillName(skillName, localizedName);
                text += localizedName;
                CuiSystemMessageManager::sendFakeSystemMessage(text, false);
                host.enqueueCommand(clientQualifiedForSkillHash(), NetworkId::cms_invalid, Unicode::String());
            }
            host.saveBoolSetting(cs_settingsSection, key, true);
        }
    }

    if (anyNewSkill && showMessage)
        host.playQualifiedForSkillEffect();                                                           // clienteffect/qualify_for_skill.cef
}

// ---- localization -------------------------------------------------------------------------------------------------------------------------------------------------
bool CuiSkillManager::localizeSkillName(const std::string &skill, Unicode::String &str) { return StringId(StringTables::Skill::names, skill).localize(str); }
bool CuiSkillManager::localizeSkillDescription(const std::string &skill, Unicode::String &str) { return StringId(StringTables::Skill::descs, skill).localize(str); }
bool CuiSkillManager::localizeSkillTitle(const std::string &title, Unicode::String &str)
{
    if (title.empty())
    {
        str.clear();
        return false;
    }
    return StringId(StringTables::Skill::titles, title).localize(str);
}
bool CuiSkillManager::localizeSkillName(const SkillObject &skill, Unicode::String &str) { return localizeSkillName(skill.getSkillName(), str); }
bool CuiSkillManager::localizeSkillDescription(const SkillObject &skill, Unicode::String &str) { return localizeSkillDescription(skill.getSkillName(), str); }
bool CuiSkillManager::localizeExpName(const std::string &expName, Unicode::String &str) { return StringId(StringTables::Exp::names, expName).localize(str); }
bool CuiSkillManager::localizeExpDescription(const std::string &expName, Unicode::String &str) { return StringId(StringTables::Exp::descs, expName).localize(str); }
bool CuiSkillManager::localizeCmdName(const std::string &cmdName, Unicode::String &str) { return StringId(StringTables::Cmd::names, cmdName).localize(str); }
bool CuiSkillManager::localizeCmdDescription(const std::string &cmdName, Unicode::String &str) { return StringId(StringTables::Cmd::descs, cmdName).localize(str); }
bool CuiSkillManager::localizeSkillModName(const std::string &modName, Unicode::String &str) { return StringId(StringTables::SkillMod::names, modName).localize(str); }
bool CuiSkillManager::localizeSkillModDesc(const std::string &modName, Unicode::String &str) { return StringId(StringTables::SkillMod::descs, modName).localize(str); }

void CuiSkillManager::formatSkillExpDescription(const SkillObject &skill, Unicode::String &str, bool showPlayerInfo, bool useLineBreak)
{
    static StringVector sv;
    sv.clear();
    formatSkillExpDescriptions(skill, sv, showPlayerInfo, useLineBreak);
    if (!sv.empty())
        str = sv.front();
}

void CuiSkillManager::formatSkillExpDescriptions(const SkillObject &skill, StringVector &sv, bool showPlayerInfo, bool useLineBreak)
{
    CuiManagersHost &host = CuiManagersHost::get();
    const bool player = host.hasPlayerCreature();
    static Unicode::String tmp;
    static Unicode::String tmp2;
    static Unicode::String localizedExpName;

    const SkillObject::ExperienceVector &ev = skill.getPrerequisiteExperienceVector();
    for (SkillObject::ExperienceVector::const_iterator it = ev.begin(); it != ev.end(); ++it)
    {
        const int expValue = it->second.first;
        localizedExpName.clear();
        localizeExpName(it->first, localizedExpName);
        CuiStringVariablesData data;
        data.sourceName = localizedExpName;
        tmp.clear();
        data.digit_i = expValue;
        CuiStringVariablesManager::process(CuiStringIdsSkill::acquire_exp_prose(), data, tmp);

        if (player && showPlayerInfo)
        {
            int playerValue = 0;
            if (!host.getPlayerExperience(it->first, playerValue))
                playerValue = 0;
            data.digit_i = playerValue;
            tmp2.clear();
            CuiStringVariablesManager::process(CuiStringIdsSkill::exp_prose(), data, tmp2);
            if (!useLineBreak)
                tmp.append(2, Unicode::unicode_char_t(' '));
            else
                tmp.push_back(Unicode::unicode_char_t('\n'));
            tmp += tmp2;
        }
        sv.push_back(tmp);
    }
}

void CuiSkillManager::formatSkillPointsDescription(const SkillObject &skill, Unicode::String &str, bool surrender)
{
    CuiStringVariablesData data;
    data.digit_i = skill.getPointsRequired();
    CuiStringVariablesManager::process(surrender ? CuiStringIdsSkill::surrender_prose() : CuiStringIdsSkill::acquire_skill_points_prose(), data, str);
}

// ---- the selections --------------------------------------------------------------------------------------------------------------------------------------------------
const std::string &CuiSkillManager::getSelectedSkill() { return s_selectedSkill; }
const std::string &CuiSkillManager::getSelectedProfession() { return s_selectedProfession; }

void CuiSkillManager::setSelectedSkill(const std::string &skillName)
{
    if (skillName == s_selectedSkill)
        return;
    if (!skillName.empty() && SkillManager::getInstance().getSkill(skillName) == nullptr)
    {
        Warning("CuiSkillManager no such skill [%s]", skillName.c_str());
        return;
    }
    s_selectedSkill = skillName;
    Transceivers::selectedSkillChanged.emitMessage(skillName);                                               // the argument, not the stored copy
}

void CuiSkillManager::setSelectedSkill(const SkillObject *skill)
{
    if (!skill)
        setSelectedSkill(std::string());
    else
        setSelectedSkill(skill->getSkillName());
}

const SkillObject *CuiSkillManager::getSelectedSkillObject()
{
    if (s_selectedSkill.empty())
        return nullptr;
    return SkillManager::getInstance().getSkill(s_selectedSkill);
}

void CuiSkillManager::setSelectedProfession(const std::string &skillName)
{
    if (skillName == s_selectedProfession)
        return;
    if (!skillName.empty())
    {
        const SkillObject *const skill = SkillManager::getInstance().getSkill(skillName);
        if (!skill)
        {
            Warning("CuiSkillManager no such profession [%s]", skillName.c_str());
            return;
        }
        if (!skill->isProfession())
        {
            Warning("CuiSkillManager [%s] is not a profession", skillName.c_str());
            return;
        }
    }
    s_selectedProfession = skillName;
    Transceivers::selectedProfessionChanged.emitMessage(skillName);
}

void CuiSkillManager::setSelectedProfession(const SkillObject *skill)
{
    if (skill)
    {
        if (!skill->isProfession())
            Warning("CuiSkillManager::setSelectedProfession Attempt to set non-profession.");
        else
            setSelectedProfession(skill->getSkillName());
    }
    setSelectedProfession(std::string());                                                                    // the original clears the selection afterwards in every case
}

// ---- the experience monitor skills ---------------------------------------------------------------------------------------------------------------------------------------
const std::string &CuiSkillManager::getExpMonitorSkill(int index)
{
    if (index < 0 || index >= cs_expMonitorSkillCount)
        return s_emptyString;
    return s_expMonitorSkills[index];
}

void CuiSkillManager::setExpMonitorSkill(int index, const std::string &skillName)
{
    if (index > 9)
        return;
    if (index < 0)
        return;      // the original indexes its table with the signed value unchecked
    std::string &slot = s_expMonitorSkills[index];
    if (slot != skillName)
    {
        if (!skillName.empty() && SkillManager::getInstance().getSkill(skillName) == nullptr)
        {
            Warning("CuiSkillManager no such skill [%s]", skillName.c_str());
            return;
        }
        slot = skillName;
        Transceivers::expMonitorSkillChanged.emitMessage(std::make_pair(index, skillName));                  // builds the pair
    }
    CurrentUserOptionManager::save();
    LocalMachineOptionManager::save();
}

const SkillObject *CuiSkillManager::getExpMonitorSkillObject(int index)
{
    if (index > 9 || index < 0)
        return nullptr;
    if (s_expMonitorSkills[index].empty())
        return nullptr;
    return SkillManager::getInstance().getSkill(s_expMonitorSkills[index]);
}

// ---- surrendering ---------------------------------------------------------------------------------------------------------------------------------------------------
void CuiSkillManager::surrenderSkill(const std::string &skillName, bool noConfirm)
{
    CuiManagersHost &host = CuiManagersHost::get();
    const SkillObject *const skill = SkillManager::getInstance().getSkill(skillName);
    if (!skill)
    {
        Warning("Can't surrender no skill");
        return;
    }

    if (!host.hasPlayerCreature())                                                                           // dynamic_cast<CreatureObject *>(Game::getPlayer)
        return;

    // skills the player owns that need this one
    static std::vector<Unicode::String> dependents;
    static Unicode::String message;
    dependents.clear();
    message.clear();
    std::vector<const SkillObject *> owned;
    host.getPlayerSkills(owned);
    for (std::vector<const SkillObject *>::const_iterator i = owned.begin(); i != owned.end(); ++i)
    {
        const SkillObject *const other = *i;
        if (other)
        {
            const SkillObject::SkillVector &prereqs = other->getPrerequisiteSkills();
            if (std::find(prereqs.begin(), prereqs.end(), skill) != prereqs.end())
            {
                message.clear();
                localizeSkillName(*other, message);
                dependents.push_back(message);
            }
        }
    }

    if (!dependents.empty())
    {
        message = CuiStringIdsSkill::err_surrender_deps().localize();
        for (std::vector<Unicode::String>::const_iterator d = dependents.begin(); d != dependents.end(); ++d)
        {
            message.push_back(Unicode::unicode_char_t('\n'));
            message += *d;
        }
        host.createInfoBox(message);
        return;
    }

    if (noConfirm)
    {
        if (host.isOfflineMode())
        {
            host.surrenderSkillOffline(*skill);
            return;
        }
        host.enqueueCommand(std::string("surrenderSkill"), NetworkId::cms_invalid, Unicode::narrowToWide(skill->getSkillName()));
        return;
    }

    host.showDeleteSkillConfirmation(s_selectedSkill);                                                        // the SELECTED skill is handed over, not the argument
}

void CuiSkillManager::surrenderSelectedSkill(bool noConfirm)
{
    const SkillObject *const skill = getSelectedSkillObject();
    if (!skill)
    {
        Warning("Can't surrender no skill");
        return;
    }
    surrenderSkill(skill->getSkillName(), noConfirm);
}

// ---- queries ---------------------------------------------------------------------------------------------------------------------------------------------------------
// the jedi state test (the player's state bits against the state a skill requires)
bool CuiSkillManager::isJediStateEligible(int playerState, unsigned required)
{
    if (required == 0)
        return true;
    switch (playerState)
    {
    case 0:
        return false;
    case 1:
        return (required & 1) != 0;
    case 2:
        return (required & 3) != 0;
    case 4:
        return (required & 7) != 0;
    case 8:
        return (required & 0xb) != 0;
    default:
        Warning("Invalid state %d found when checking skill eligibility", playerState);
        return false;
    }
}

const std::vector<const SkillObject *> &CuiSkillManager::getAcquirableSkills()
{
    s_acquirableSkills.clear();
    CuiManagersHost &host = CuiManagersHost::get();
    if (!host.hasPlayerCreature())
        return s_acquirableSkills;

    const int playerState = host.getPlayerJediState();                                                         // PlayerObject +0x6B0 (the jedi state variable's value)

    const std::unordered_map<std::string, SkillObject *> &skills = SkillManager::getInstance().getSkillMap();
    for (std::unordered_map<std::string, SkillObject *>::const_iterator it = skills.begin(); it != skills.end(); ++it)
    {
        const SkillObject *const skill = it->second;
        if (skill && !skill->isProfession() && !skill->isGodOnly() && !host.playerHasSkill(skill))
        {
            if (isJediStateEligible(playerState, static_cast<unsigned>(skill->getJediStateRequired())) && prerequisiteSkillsOwned(*skill))
                s_acquirableSkills.push_back(skill);
        }
    }
    std::sort(s_acquirableSkills.begin(), s_acquirableSkills.end());                                          // introsort on the pointer values
    return s_acquirableSkills;
}

// public since the skills screens call it too
bool CuiSkillManager::arePrerequisiteSkillsOwned(const SkillObject &skill) { return prerequisiteSkillsOwned(skill); }

void CuiSkillManager::getSkillsRequiring(const SkillObject *skill, std::vector<const SkillObject *> &out)
{
    const std::unordered_map<std::string, SkillObject *> &skills = SkillManager::getInstance().getSkillMap();
    for (std::unordered_map<std::string, SkillObject *>::const_iterator it = skills.begin(); it != skills.end(); ++it)
    {
        const SkillObject *const other = it->second;
        if (other)
        {
            const SkillObject::SkillVector &prereqs = other->getPrerequisiteSkills();
            if (std::find(prereqs.begin(), prereqs.end(), skill) != prereqs.end())
                out.push_back(other);
        }
    }
}

// ---- the self test -----------------------------------------------------------------------------------------------------------------------------------------------------
void CuiSkillManager::testSkillSystem(bool /*verbose*/)
{
    CuiManagersHost &host = CuiManagersHost::get();
    const std::unordered_map<std::string, SkillObject *> &skills = SkillManager::getInstance().getSkillMap();
    Unicode::String text;
    int index = 0;
    for (std::unordered_map<std::string, SkillObject *>::const_iterator it = skills.begin(); it != skills.end(); ++it, ++index)
    {
        text.clear();
        const std::string &key = it->first;
        const SkillObject *const skill = it->second;
        if (key.empty())
            Warning("CuiSkillManager::testSkillSystem: %3d empty skill name found", index);
        if (!skill)
        {
            Warning("CuiSkillManager::testSkillSystem: %3d null skill found for [%s]", index, key.c_str());
            continue;
        }

        bool speciesSkill = false;
        if (skill->isGodOnly())
        {
            // a god only skill is still tested when its parent is the "species" skill (area, string)
            static const std::string species("species");
            const SkillObject *const prev = skill->getPrevSkill();
            if (!prev || prev->getSkillName() != species)
                continue;
            speciesSkill = true;
        }

        localizeSkillName(*skill, text);
        localizeSkillDescription(*skill, text);
        if (speciesSkill || !skill->hasNextSkillBoxes())
        {
            if (skill->isTitle())
                localizeSkillTitle(key, text);

            const SkillObject::StringVector &commands = skill->getCommandsProvided();
            for (SkillObject::StringVector::const_iterator c = commands.begin(); c != commands.end(); ++c)
            {
                const std::string lowered = Unicode::toLower(*c);                                                // the names are lowered first
                localizeCmdName(lowered, text);
                localizeCmdDescription(lowered, text);
            }

            const SkillObject::StringVector &granted = skill->getSchematicsGranted();
            for (SkillObject::StringVector::const_iterator s = granted.begin(); s != granted.end(); ++s)
                testSchematicGroup(Unicode::toLower(*s), key, "granted");                                         // string

            const SkillObject::StringVector &revoked = skill->getSchematicsRevoked();
            for (SkillObject::StringVector::const_iterator s = revoked.begin(); s != revoked.end(); ++s)
                testSchematicGroup(Unicode::toLower(*s), key, "revoked");                                         // string

            bool multiple = false;
            const SkillObject::ExperienceVector &ev = skill->getPrerequisiteExperienceVector();
            for (SkillObject::ExperienceVector::const_iterator e = ev.begin(); e != ev.end(); ++e)
            {
                if (multiple)
                    Warning("CuiSkillManager::testSkillSystem: %3d skill [%s] has multiple exp requirements", index, key.c_str());
                multiple = true;
                localizeExpName(e->first, text);
                localizeExpDescription(e->first, text);
            }

            const SkillObject::GenericModVector &mods = skill->getStatisticModifiers();
            for (SkillObject::GenericModVector::const_iterator m = mods.begin(); m != mods.end(); ++m)
            {
                const int value = m->second;
                if (_strnicmp(m->first.c_str(), "private_", 8) != 0)                                              // _strnicmp of the first 8 characters, string
                {
                    localizeSkillModName(m->first, text);
                    localizeSkillModDesc(m->first, text);
                }
                if (value < 1)
                    Warning("CuiSkillManager::testSkillSystem: %3d skill [%s] modifier [%s] has invalid value [%d]", index, key.c_str(), m->first.c_str(), value);
            }
        }
    }

    // every client visible command
    const CommandTable::CommandMap &commands = CommandTable::getCommandMap();
    for (CommandTable::CommandMap::const_iterator c = commands.begin(); c != commands.end(); ++c)
    {
        const Command &command = c->second;
        if (command.m_visibleToClients > 0)                                                                       // Command +0x6C (node +0x80)
        {
            const std::string name = Unicode::toLower(command.m_commandName);                                     // the lower case of the node's name (+0x14)
            text.clear();
            localizeCmdName(name, text);
            localizeCmdDescription(name, text);
            if (command.m_visibleToClients > 2)
                host.testCommandIcon(name);                                                                       // CuiDragInfo(command, "/" + name) + icon lookup
        }
    }
    CuiManagersHost::unimplemented("CuiSkillManager::testSkillSystem: the SkillManager hash_map iteration order of the original is not reproduced (std::unordered_map order)");
}
