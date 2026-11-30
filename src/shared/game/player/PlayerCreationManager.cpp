// PlayerCreationManager.cpp -- see PlayerCreationManager.h.
#include "PlayerCreationManager.h"

#include "DataTable.h"
#include "DataTableManager.h"
#include "Iff.h"
#include "IffSource.h"
#include "SkillManager.h"
#include "SkillObject.h"
#include "Tag.h"
#include "UtilityDiag.h"

#include <cstring>
#include <memory>

namespace
{
    const Tag TAG_PFDT = TAG_STR("PFDT");
    const Tag TAG_PRFI = TAG_STR("PRFI");
    const Tag TAG_SKLS = TAG_STR("SKLS");
    const Tag TAG_SKIL = TAG_STR("SKIL");
    const Tag TAG_PTMP = TAG_STR("PTMP");
    const Tag TAG_ITEM = TAG_STR("ITEM");
    const Tag TAG_NAME = TAG_STR("NAME");
    const Tag TAG_DATA = TAG_STR("DATA");
    const Tag TAG_0000 = TAG_STR("0000");

    bool s_installed = false;
    bool s_useServerTemplates = false;

    const std::string sharedTemplatePre("object/creature/player/shared_");      // initialised by a static initialiser in the original
    const std::string sharedTemplatePost(".iff");
    const std::string s_racialModsIffName("datatables/creation/racial_mods.iff");
    const std::string s_professionModsIffName("datatables/creation/profession_mods.iff");
    const std::string ms_filename("creation/profession_defaults.iff");

    std::map<std::string, std::vector<int> > m_racialModifiers;
    std::map<std::string, std::vector<int> > m_professionModifiers;
    std::map<std::string, std::vector<std::pair<int, int> > > m_racialMinMaxes;
    std::map<std::string, int> m_racialTotals;

    struct ProfessionInfo                                       // sizeof 0x18
    {
        PlayerCreationManager::SkillVector skills;                                              // +0x00
        std::map<std::string, PlayerCreationManager::EqVector> eq;                              // +0x0c

        const PlayerCreationManager::EqVector *getEqVector(const std::string &sharedTemplateName) const    // find
        {
            std::map<std::string, PlayerCreationManager::EqVector>::const_iterator it = eq.find(sharedTemplateName);
            return it == eq.end() ? 0 : &it->second;
        }
        bool load(const std::string &filename);
    };
    typedef std::pair<std::string, ProfessionInfo> ProfessionInfoPair;
    typedef std::vector<ProfessionInfoPair> ProfessionVector;
    ProfessionVector *s_profVector = 0;

    bool ProfessionInfo::load(const std::string &filename)
    {
        Iff iff;
        if (!IffSource::open(filename, iff, true))
        {
            ::WarningStrictFatal("Specified PlayerCreationManager file '%s' could not be opened.", filename.c_str());
            return false;
        }
        if (!iff.enterForm(TAG_PRFI))
        {
            ::WarningStrictFatal("PlayerCreationManager '%s' no PRFI form found.", filename.c_str());
            return false;
        }
        if (!iff.enterForm(TAG_0000))
        {
            ::WarningStrictFatal("PlayerCreationManager '%s' no 0000 form found.", filename.c_str());
            return false;
        }
        if (!iff.enterForm(TAG_SKLS))
        {
            ::WarningStrictFatal("PlayerCreationManager '%s' no 0000 form found.", filename.c_str());     // sic: the same text as the 0000 failure
            return false;
        }

        skills.clear();
        skills.reserve(iff.getNumberOfBlocksLeft());
        while (iff.enterChunk(TAG_SKIL))
        {
            skills.push_back(iff.read_string());
            iff.exitChunk();
        }
        iff.exitForm();

        int ptmp_count = 0;
        eq.clear();
        for (; iff.enterForm(TAG_PTMP); ++ptmp_count)
        {
            std::string playerTemplateStr;
            if (iff.enterChunk(TAG_NAME))
            {
                playerTemplateStr = iff.read_string();
                iff.exitChunk();
            }
            if (playerTemplateStr.empty())
            {
                ::WarningStrictFatal("PlayerCreationManager '%s' empty player template string in PTMP form %d.", filename.c_str(), ptmp_count);
                return false;
            }

            PlayerCreationManager::EqVector v;
            v.reserve(iff.getNumberOfBlocksLeft());
            while (iff.enterChunk(TAG_ITEM))
            {
                const int32_t arrangement = iff.read_int32();
                const std::string itemShared = iff.read_string();
                const std::string itemServer = iff.read_string();
                v.push_back(PlayerCreationManager::EqInfo(arrangement, itemShared, itemServer));
                iff.exitChunk();
            }
            eq.insert(std::make_pair(playerTemplateStr, v));       // an existing entry is kept
            iff.exitForm();
        }

        if (ptmp_count == 0)
        {
            UtilityDiag::warning("PlayerCreationManager file '%s' contained no PTMP forms.", filename.c_str());
            return false;
        }
        return true;
    }

    const ProfessionInfo *getProfessionInfo(const std::string &profession)
    {
        if (!s_profVector)
            return 0;
        for (ProfessionVector::const_iterator it = s_profVector->begin(); it != s_profVector->end(); ++it)
            if (!_stricmp(profession.c_str(), it->first.c_str()))
                return &it->second;
        return 0;
    }

    int getRequiredInt(const DataTable &t, const char *column, int row) { return t.getIntValue(std::string(column), row); }
}

// ======================================================================

bool PlayerCreationManager::sanityCheckPath(std::string &path)
{
    bool found = false;
    for (size_t pos = path.find('\\'); pos != std::string::npos; pos = path.find('\\', pos))
    {
        found = true;
        path[pos] = '/';
    }
    return found;
}

PlayerCreationManager::EqInfo::EqInfo(int32_t i, const std::string &a, const std::string &b)
    : arrangement(i), sharedTemplateName(a), serverTemplateName(s_useServerTemplates ? b : std::string())
{
    if (sanityCheckPath(sharedTemplateName))
        UtilityDiag::warning("Bad shared template path: %s", a.c_str());

    if (s_useServerTemplates && b.empty())
    {
        serverTemplateName = sharedTemplateName;
        static const std::string shared_str("/shared_");
        static const std::string shared_str_replacement("/");
        const size_t sharedPos = serverTemplateName.find(shared_str);
        if (sharedPos != std::string::npos)
            serverTemplateName.replace(sharedPos, shared_str.size(), shared_str_replacement);
    }
    else
    {
        if (sanityCheckPath(serverTemplateName))
            UtilityDiag::warning("Bad server template path: %s", b.c_str());
    }
}

bool PlayerCreationManager::isInstalled() { return s_installed; }

void PlayerCreationManager::install(bool useServerTemplate)
{
    s_installed = true;
    s_useServerTemplates = useServerTemplate;
    init();
}

void PlayerCreationManager::remove()
{
    clear();
    s_installed = false;
}

void PlayerCreationManager::clear()
{
    m_racialModifiers.clear();
    m_racialMinMaxes.clear();
    m_racialTotals.clear();
    m_professionModifiers.clear();
    delete s_profVector;
    s_profVector = 0;
}

void PlayerCreationManager::init()
{
    initializeProfMap(ms_filename);
    loadRacialModifiers();
    loadProfessionModifiers();
    buildRacialMinsMaxes();
}

bool PlayerCreationManager::initializeProfMap(const std::string &filename)
{
    Iff iff;
    if (!IffSource::open(filename, iff, true))
    {
        ::WarningStrictFatal("Specified PlayerCreationManager file '%s' could not be opened.", filename.c_str());
        return false;
    }
    if (!iff.enterForm(TAG_PFDT))
    {
        ::WarningStrictFatal("PlayerCreationManager '%s' no PFDT form found.", filename.c_str());
        return false;
    }
    if (!iff.enterForm(TAG_0000))
    {
        ::WarningStrictFatal("PlayerCreationManager '%s' no 0000 form found.", filename.c_str());
        return false;
    }

    if (s_profVector)
        s_profVector->clear();
    else
        s_profVector = new ProfessionVector;

    int dataCount = 0;
    while (iff.enterChunk(TAG_DATA))
    {
        const std::string profession = iff.read_string();
        const std::string profFilename = iff.read_string();

        ProfessionInfo pinfo;
        if (pinfo.load(profFilename))
            s_profVector->push_back(std::make_pair(profession, pinfo));
        else
            UtilityDiag::warning("Unable to load PlayerCreationManager file for profession %s: %s", profession.c_str(), profFilename.c_str());
        iff.exitChunk();
        ++dataCount;
    }
    if (!dataCount)
        UtilityDiag::warning("No DATA items found in %s", filename.c_str());
    return true;
}

bool PlayerCreationManager::getDefaults(const std::string &sharedTemplateName, const std::string &profession, AttribVector &attribs, const SkillVector *&skills, const EqVector *&eq)
{
    const ProfessionInfo *pinfo = getProfessionInfo(profession);
    if (!pinfo)
    {
        UtilityDiag::warning("Unable to load PlayerCreationManager for profession %s", profession.c_str());
        return false;
    }
    getAttribsForRaceProfession(sharedTemplateName, profession, attribs);
    skills = &pinfo->skills;

    std::string actualTemplateName = sharedTemplateName;
    if (sanityCheckPath(actualTemplateName))
        UtilityDiag::warning("Bad shared template path: %s", sharedTemplateName.c_str());
    eq = pinfo->getEqVector(actualTemplateName);
    return true;
}

void PlayerCreationManager::getAttribsForRaceProfession(const std::string &sharedTemplateName, const std::string &profession, AttribVector &attribs)
{
    attribs.clear();
    std::map<std::string, std::vector<int> >::const_iterator raceIt = m_racialModifiers.find(sharedTemplateName);
    if (raceIt == m_racialModifiers.end())
        return;
    std::map<std::string, std::vector<int> >::const_iterator profIt = m_professionModifiers.find(profession);
    if (profIt == m_professionModifiers.end())
        return;
    // The binary indexes both vectors for nine attributes without any size check.  An entry created by an earlier getRacialModifiers / getProfessionModifiers
    // call for an unknown name (std::map::operator[] inserts an empty vector) makes that read a null dereference there; the reconstruction returns the empty
    // list instead.
    if (raceIt->second.size() < static_cast<size_t>(cms_numberOfAttributes) || profIt->second.size() < static_cast<size_t>(cms_numberOfAttributes))
        return;
    for (int i = 0; i < cms_numberOfAttributes; ++i)
        attribs.push_back(raceIt->second[static_cast<size_t>(i)] + profIt->second[static_cast<size_t>(i)]);
}

void PlayerCreationManager::loadRacialModifiers()
{
    std::vector<int> modifiers;
    DataTable dataTable;
    Iff racialModsIff;
    IffSource::open(s_racialModsIffName, racialModsIff, false);
    dataTable.load(racialModsIff);

    for (int row = 0; row < dataTable.getNumRows(); ++row)
    {
        const std::string &maleTemplate = dataTable.getStringValue("male_template", row);
        const std::string &femaleTemplate = dataTable.getStringValue("female_template", row);
        const int health = getRequiredInt(dataTable, "health", row);
        const int strength = getRequiredInt(dataTable, "strength", row);
        const int constitution = getRequiredInt(dataTable, "constitution", row);
        const int action = getRequiredInt(dataTable, "action", row);
        const int quickness = getRequiredInt(dataTable, "quickness", row);
        const int stamina = getRequiredInt(dataTable, "stamina", row);
        const int mind = getRequiredInt(dataTable, "mind", row);
        const int focus = getRequiredInt(dataTable, "focus", row);
        const int willpower = getRequiredInt(dataTable, "willpower", row);

        modifiers.push_back(health);
        modifiers.push_back(strength);
        modifiers.push_back(constitution);
        modifiers.push_back(action);
        modifiers.push_back(quickness);
        modifiers.push_back(stamina);
        modifiers.push_back(mind);
        modifiers.push_back(focus);
        modifiers.push_back(willpower);

        m_racialModifiers[sharedTemplatePre + maleTemplate + sharedTemplatePost] = modifiers;
        m_racialModifiers[sharedTemplatePre + femaleTemplate + sharedTemplatePost] = modifiers;
        modifiers.clear();
    }
}

void PlayerCreationManager::loadProfessionModifiers()
{
    std::vector<int> modifiers;
    DataTable dataTable;
    Iff professionModsIff;
    IffSource::open(s_professionModsIffName, professionModsIff, false);
    dataTable.load(professionModsIff);

    for (int row = 0; row < dataTable.getNumRows(); ++row)
    {
        const std::string &profession = dataTable.getStringValue("profession", row);
        const int health = getRequiredInt(dataTable, "health", row);
        const int strength = getRequiredInt(dataTable, "strength", row);
        const int constitution = getRequiredInt(dataTable, "constitution", row);
        const int action = getRequiredInt(dataTable, "action", row);
        const int quickness = getRequiredInt(dataTable, "quickness", row);
        const int stamina = getRequiredInt(dataTable, "stamina", row);
        const int mind = getRequiredInt(dataTable, "mind", row);
        const int focus = getRequiredInt(dataTable, "focus", row);
        const int willpower = getRequiredInt(dataTable, "willpower", row);
        // (the binary also tracks the per-attribute maxima of all non-"jedi" rows in locals; they are never used)

        modifiers.push_back(health);
        modifiers.push_back(strength);
        modifiers.push_back(constitution);
        modifiers.push_back(action);
        modifiers.push_back(quickness);
        modifiers.push_back(stamina);
        modifiers.push_back(mind);
        modifiers.push_back(focus);
        modifiers.push_back(willpower);

        m_professionModifiers[profession] = modifiers;
        modifiers.clear();
    }
}

void PlayerCreationManager::buildRacialMinsMaxes()
{
    const DataTable *dt = DataTableManager::getTable(std::string("datatables/creation/attribute_limits.iff"), true);
    if (!dt)
    {
        ::WarningStrictFatal("Unable to read the attribute_limits datatable");
        return;
    }

    const int numAttribs = dt->getNumColumns() - 1;
    for (int row = 0; row < dt->getNumRows(); ++row)
    {
        const std::string &maleTemplate = dt->getStringValue(0, row);
        const std::string &femaleTemplate = dt->getStringValue(1, row);
        std::vector<std::pair<int, int> > raceMinMaxes;
        int i;
        for (i = 2; i < numAttribs; i += 2)
            raceMinMaxes.push_back(std::make_pair(dt->getIntValue(i, row), dt->getIntValue(i + 1, row)));

        m_racialMinMaxes[sharedTemplatePre + maleTemplate + sharedTemplatePost] = raceMinMaxes;
        m_racialMinMaxes[sharedTemplatePre + femaleTemplate + sharedTemplatePost] = raceMinMaxes;
        m_racialTotals[sharedTemplatePre + maleTemplate + sharedTemplatePost] = dt->getIntValue(i, row);
        m_racialTotals[sharedTemplatePre + femaleTemplate + sharedTemplatePost] = dt->getIntValue(i, row);
    }
}

bool PlayerCreationManager::getRacialModifiers(const std::string &sharedTemplateName, std::vector<int> &modifiers)
{
    if (m_racialModifiers[sharedTemplateName].size() != static_cast<size_t>(cms_numberOfAttributes))
        return false;
    modifiers = m_racialModifiers[sharedTemplateName];
    return true;
}

bool PlayerCreationManager::getProfessionModifiers(const std::string &profession, std::vector<int> &modifiers)
{
    if (m_professionModifiers[profession].size() != static_cast<size_t>(cms_numberOfAttributes))
        return false;
    modifiers = m_professionModifiers[profession];
    return true;
}

bool PlayerCreationManager::getRacialMinMaxes(const std::string &sharedTemplateName, std::vector<std::pair<int, int> > &minMaxes)
{
    if (m_racialMinMaxes[sharedTemplateName].size() != static_cast<size_t>(cms_numberOfAttributes))
        return false;
    minMaxes = m_racialMinMaxes[sharedTemplateName];
    return true;
}

bool PlayerCreationManager::getRacialTotal(const std::string &sharedTemplateName, int &total)
{
    if (m_racialMinMaxes[sharedTemplateName].size() != static_cast<size_t>(cms_numberOfAttributes))
        return false;
    total = m_racialTotals[sharedTemplateName];
    return true;
}

void PlayerCreationManager::getProfessionVector(StringVector &sv, const std::string &categoryName)
{
    sv.clear();
    if (!s_profVector)
        return;
    sv.reserve(s_profVector->size());
    for (ProfessionVector::const_iterator it = s_profVector->begin(); it != s_profVector->end(); ++it)
    {
        const std::string &skillName = it->first;
        const SkillObject *skill = SkillManager::getInstance().getSkill(skillName);
        if (!skill)
        {
            UtilityDiag::warning("Invalid profession name in PlayerCreationManager: %s", skillName.c_str());
            continue;
        }
        const SkillObject *category = skill->findCategory();
        if (category && (categoryName.empty() || category->getSkillName() == categoryName))
            sv.push_back(skillName);
    }
}

int PlayerCreationManager::getProfessionCount() { return s_profVector ? static_cast<int>(s_profVector->size()) : 0; }
bool PlayerCreationManager::getUseServerTemplates() { return s_useServerTemplates; }
