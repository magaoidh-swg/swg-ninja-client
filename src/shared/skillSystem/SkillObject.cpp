// SkillObject.cpp -- see SkillObject.h for the layout.
#include "SkillObject.h"

#include "DataTable.h"
#include "GameDataText.h"
#include "SkillManager.h"
#include "UtilityDiag.h"

#include <algorithm>
#include <cstdlib>
#include <functional>

// ---------------------------------------------------------------------------------------------------------------------
// column names
const char *const SkillObject::Columns::graphType = "GRAPH_TYPE";
const char *const SkillObject::Columns::name = "NAME";
const char *const SkillObject::Columns::skillsRequiredCount = "SKILLS_REQUIRED_COUNT";
const char *const SkillObject::Columns::skillsRequired = "SKILLS_REQUIRED";
const char *const SkillObject::Columns::preclusionSkills = "PRECLUSION_SKILLS";
const char *const SkillObject::Columns::xpType = "XP_TYPE";
const char *const SkillObject::Columns::xpCost = "XP_COST";
const char *const SkillObject::Columns::xpCap = "XP_CAP";
const char *const SkillObject::Columns::speciesRequired = "SPECIES_REQUIRED";
const char *const SkillObject::Columns::missionsRequired = "MISSIONS_REQUIRED";
const char *const SkillObject::Columns::jediStateRequired = "JEDI_STATE_REQUIRED";
const char *const SkillObject::Columns::isHidden = "IS_HIDDEN";
const char *const SkillObject::Columns::functionalDescription = "FUNCTIONAL_DESCRIPTION";
const char *const SkillObject::Columns::professionMultiplier = "PROFESSION_MULTIPLIER";
const char *const SkillObject::Columns::commands = "COMMANDS";
const char *const SkillObject::Columns::skillMods = "SKILL_MODS";
const char *const SkillObject::Columns::title = "TITLE";
const char *const SkillObject::Columns::pointsRequired = "POINTS_REQUIRED";
const char *const SkillObject::Columns::parent = "PARENT";
const char *const SkillObject::Columns::godOnly = "GOD_ONLY";
const char *const SkillObject::Columns::schematicsGranted = "SCHEMATICS_GRANTED";
const char *const SkillObject::Columns::schematicsRevoked = "SCHEMATICS_REVOKED";
const char *const SkillObject::Columns::apprenticeshipsRequired = "APPRENTICESHIPS_REQUIRED";
const char *const SkillObject::Columns::isTitle = "IS_TITLE";
const char *const SkillObject::Columns::isProfession = "IS_PROFESSION";
const char *const SkillObject::Columns::moneyRequired = "MONEY_REQUIRED";
const char *const SkillObject::rootSkillName = "skill_system_root";

// ---------------------------------------------------------------------------------------------------------------------
SkillObject::SkillData::SkillData() :
    prerequisiteSkillsRequiredCount(0),
    apprenticeshipsRequired(0),
    moneyRequired(0),
    jediStateRequired(0),
    graphType(4),                                                       // param_1[0x1a] = 4 (fourByFour); found by the differential test
    skillName("UNINITIALIZED SKILL"),
    pointsRequired(0),
    prevSkill(0),
    isProfession(false),
    isTitle(false),
    godOnly(false),
    isHidden(false)
{
    // the original also sets obj+0x8c = 1 (never read by any accessor or by load) and constructs a second "UNINITIALIZED SKILL" string at +0x78 (unused by the load path) and sets +0x84 = 1.
}

SkillObject::SkillObject() : d() {}
SkillObject::~SkillObject() {}

const SkillObject::ExperiencePair *SkillObject::getPrerequisiteExperience() const
{
    if (d.prerequisiteExperience.empty())
        return 0;
    return &d.prerequisiteExperience[0];
}

// lower_bound over the sorted commands, then equality
bool SkillObject::hasCommand(const std::string &commandName) const
{
    std::vector<std::string>::const_iterator it = std::lower_bound(d.commandsProvided.begin(), d.commandsProvided.end(), commandName);
    return it != d.commandsProvided.end() && !(commandName < *it);
}

// the category is the skill whose parent is the (parentless) root -- the 2nd level of the hierarchy.
const SkillObject *SkillObject::findCategory() const
{
    const SkillObject *p = this;
    while (p)
    {
        const SkillObject *prev = p->d.prevSkill;
        if (prev && prev->d.prevSkill == 0)
            return p;
        p = prev;
    }
    return 0;
}

// ---------------------------------------------------------------------------------------------------------------------
static void sortByPointer(std::vector<const SkillObject *> &v)
{
    // introsort + insertion sort over the raw pointer values
    std::sort(v.begin(), v.end(), std::less<const SkillObject *>());
}

void SkillObject::loadPrerequisiteSkills(const DataTable &t, int row)
{
    const std::string &cell = t.getStringValue(Columns::skillsRequired, row);
    std::vector<std::string> names;
    GameDataText::tokenizeList(cell, names);
    SkillManager &manager = SkillManager::getInstance();
    for (size_t i = 0; i < names.size(); ++i)
    {
        const SkillObject *skill = manager.getSkill(names[i]);
        if (!skill)
            UtilityDiag::warning("prerequisiteSkills skill [%s] does not exist", names[i].c_str());
        else
            d.prerequisiteSkills.push_back(skill);
    }
    sortByPointer(d.prerequisiteSkills);
}

void SkillObject::loadPreclusionSkills(const DataTable &t, int row)
{
    const std::string &cell = t.getStringValue(Columns::preclusionSkills, row);
    std::vector<std::string> names;
    GameDataText::tokenizeList(cell, names);
    SkillManager &manager = SkillManager::getInstance();
    for (size_t i = 0; i < names.size(); ++i)
    {
        const SkillObject *skill = manager.getSkill(names[i]);
        if (!skill)
            UtilityDiag::warning("preclusion skill [%s] does not exist", names[i].c_str());
        else
            d.preclusionSkills.push_back(skill);
    }
    sortByPointer(d.preclusionSkills);
}

void SkillObject::loadPrerequisiteExperience(const DataTable &t, int row)
{
    const int xpCost = t.getIntValue(Columns::xpCost, row);
    const int xpCap = t.getIntValue(Columns::xpCap, row);
    if (xpCost > 0 || xpCap > 0)
    {
        const std::string &type = t.getStringValue(Columns::xpType, row);
        if (type.empty())
            UtilityDiag::warning("Nonzero experience specified but empty experience name on row %d", row);
        else
            d.prerequisiteExperience.push_back(ExperiencePair(type, XpPair(xpCost, xpCap)));
    }
}

void SkillObject::loadPrerequisiteSpecies(const DataTable &t, int row)
{
    const std::string &cell = t.getStringValue(Columns::speciesRequired, row);
    std::vector<std::string> names;
    GameDataText::tokenizeList(cell, names);
    for (size_t i = 0; i < names.size(); ++i)
        d.prerequisiteSpecies.push_back(SpeciesFlag(names[i], true));
}

void SkillObject::loadMissionsRequired(const DataTable &t, int row)
{
    const std::string &cell = t.getStringValue(Columns::missionsRequired, row);
    GameDataText::tokenizeList(cell, d.missionsRequired);
    std::sort(d.missionsRequired.begin(), d.missionsRequired.end());
}

void SkillObject::loadCommands(const DataTable &t, int row)
{
    GameDataText::tokenizeList(t.getStringValue(Columns::commands, row), d.commandsProvided);
    std::sort(d.commandsProvided.begin(), d.commandsProvided.end());
}

void SkillObject::loadSchematicsGranted(const DataTable &t, int row)
{
    GameDataText::tokenizeList(t.getStringValue(Columns::schematicsGranted, row), d.schematicsGranted);
    std::sort(d.schematicsGranted.begin(), d.schematicsGranted.end());
}

void SkillObject::loadSchematicsRevoked(const DataTable &t, int row)
{
    GameDataText::tokenizeList(t.getStringValue(Columns::schematicsRevoked, row), d.schematicsRevoked);
    std::sort(d.schematicsRevoked.begin(), d.schematicsRevoked.end());
}

void SkillObject::loadStatisticModifiers(const DataTable &t, int row)
{
    std::vector<std::string> entries;
    GameDataText::tokenizeList(t.getStringValue(Columns::skillMods, row), entries);
    for (size_t i = 0; i < entries.size(); ++i)
    {
        const std::string &entry = entries[i];
        const size_t split = entries[i].empty() ? std::string::npos : entry.find('=');
        if (split == std::string::npos)
            UtilityDiag::warning("Statistic modifier without an = [%s], skill=%s", entry.c_str(), d.skillName.c_str());
        else
            d.statisticModifiers.push_back(GenericMod(entry.substr(0, split), std::atoi(entry.c_str() + split + 1)));   // atoi
    }
}

void SkillObject::connectLinks(const DataTable &t, const std::string &parentName)
{
    if (!parentName.empty())
    {
        const SkillObject *parent = SkillManager::getInstance().getSkill(parentName);
        if (parent)
            d.prevSkill = parent;
    }

    std::string searchName = d.skillName;
    if (searchName == rootSkillName)
        searchName.clear();

    const int rows = t.getNumRows();
    for (int i = 0; i < rows; ++i)
    {
        if (t.getStringValue(Columns::parent, i) == searchName)
        {
            const std::string &nextName = t.getStringValue(Columns::name, i);
            const SkillObject *next = SkillManager::getInstance().getSkill(nextName);
            if (!next)
                UtilityDiag::warning("Could not find skill %s in DataTable", nextName.c_str());
            else
                d.nextSkillBoxes.push_back(next);
        }
    }
}

bool SkillObject::load(const DataTable &t, const std::string &skillName)
{
    if (skillName == rootSkillName)
    {
        d = SkillData();
        d.skillName = skillName;
        connectLinks(t, std::string());
        return true;
    }

    const int nameColumn = t.findColumnNumber(Columns::name);
    if (nameColumn == -1)
    {
        UtilityDiag::warning("SkillObject::load Could not find column %s in DataTable", Columns::name);
        return false;
    }

    const int row = t.searchColumnString(nameColumn, skillName);
    if (row == -1)
    {
        d = SkillData();
        UtilityDiag::warning("SkillObject::load Could not find skill %s in DataTable", skillName.c_str());
        return false;
    }

    d = SkillData();
    d.skillName = skillName;

    d.graphType = t.getIntValue(Columns::graphType, row);
    d.pointsRequired = t.getIntValue(Columns::pointsRequired, row);
    d.jediStateRequired = t.getIntValue(Columns::jediStateRequired, row);
    d.isHidden = t.getIntValue(Columns::isHidden, row) != 0;

    loadPrerequisiteSkills(t, row);
    loadPreclusionSkills(t, row);
    loadPrerequisiteExperience(t, row);
    loadPrerequisiteSpecies(t, row);
    loadMissionsRequired(t, row);

    d.prerequisiteSkillsRequiredCount = t.getIntValue(Columns::skillsRequiredCount, row);
    if (d.prerequisiteSkillsRequiredCount < 0 || static_cast<int>(d.prerequisiteSkills.size()) < d.prerequisiteSkillsRequiredCount)
    {
        UtilityDiag::warning("Skill %s has prerequisiteSkillsNeeded out of range (0-%d). Setting to 0.", skillName.c_str(),
                             static_cast<int>(d.prerequisiteSkills.size()));
        d.prerequisiteSkillsRequiredCount = 0;
    }

    d.godOnly = t.getIntValue(Columns::godOnly, row) != 0;
    d.moneyRequired = t.getIntValue(Columns::moneyRequired, row);

    std::string parent = t.getStringValue(Columns::parent, row);
    if (parent.empty())
        parent = rootSkillName;
    connectLinks(t, parent);

    loadCommands(t, row);
    loadSchematicsGranted(t, row);
    loadSchematicsRevoked(t, row);
    loadStatisticModifiers(t, row);

    d.apprenticeshipsRequired = t.getIntValue(Columns::apprenticeshipsRequired, row);
    d.isTitle = t.getIntValue(Columns::isTitle, row) != 0;
    d.isProfession = t.getIntValue(Columns::isProfession, row) != 0;
    return true;
}
