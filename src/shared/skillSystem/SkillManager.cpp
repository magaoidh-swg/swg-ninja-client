// SkillManager.cpp -- reconstruction of SkillManager. See SkillManager.h.
#include "SkillManager.h"

#include "DataTable.h"
#include "DataTableManager.h"
#include "ExitChain.h"
#include "SkillObject.h"
#include "UtilityDiag.h"

namespace
{
    SkillManager *s_instance = 0;
    void removeAtExit() { SkillManager::remove(); }
}

const char *const SkillManager::skillsTableName = "datatables/skill/skills.iff";
const char *const SkillManager::xpLimitsTableName = "datatables/skill/xp_limits.iff";

SkillManager::SkillManager() :
    m_skillMap(100),
    m_skillTable(0),
    m_xpLimitMap(100),
    m_xpLimitTable(0)
{
    m_skillTable = DataTableManager::getTable(skillsTableName, true);
    m_xpLimitTable = DataTableManager::getTable(xpLimitsTableName, true);
}

SkillManager::~SkillManager()
{
    for (std::unordered_map<std::string, SkillObject *>::iterator it = m_skillMap.begin(); it != m_skillMap.end(); ++it)
        delete it->second;
    m_skillMap.clear();
    m_skillTable = 0;
    m_xpLimitTable = 0;
}

void SkillManager::install()
{
    // The original wraps this in an InstallTimer ("SkillManager::install") and does not guard against double install
    // (the previous singleton pointer would simply be overwritten); leaking it is not reproduced -- delete the old one.
    if (s_instance)
        delete s_instance;
    s_instance = new SkillManager;
    s_instance->loadRootSkill();
    s_instance->initXpLimits();
    ExitChain::add(removeAtExit, "SkillManager");
}

void SkillManager::remove()
{
    delete s_instance;
    s_instance = 0;
}

bool SkillManager::isInstalled() { return s_instance != 0; }

SkillManager &SkillManager::getInstance()
{
    if (!s_instance)
        install();
    return *s_instance;
}

void SkillManager::loadRootSkill()
{
    getSkill(SkillObject::rootSkillName);
}

bool SkillManager::isValidSkillName(const std::string &name)
{
    return name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-") == std::string::npos;
}

const SkillObject *SkillManager::getSkill(const std::string &skillName)
{
    if (skillName.empty() || !isValidSkillName(skillName))
        return 0;
    std::unordered_map<std::string, SkillObject *>::const_iterator it = m_skillMap.find(skillName);
    if (it == m_skillMap.end())
        return loadSkill(skillName);
    return it->second;
}

SkillObject *SkillManager::loadSkill(const std::string &skillName)
{
    if (skillName.empty() || !isValidSkillName(skillName))
        return 0;
    std::unordered_map<std::string, SkillObject *>::const_iterator it = m_skillMap.find(skillName);
    if (it != m_skillMap.end())
        return it->second;

    SkillObject *skill = new SkillObject;
    m_skillMap.insert(std::make_pair(skillName, skill));        // registered before loading so parent/child links can resolve
    bool ok = false;
    if (m_skillTable)
        ok = skill->load(*m_skillTable, skillName);
    else
        UtilityDiag::warning("SkillObject::load: no skills table");     // not in the binary: a null table would crash there
    if (!ok)
    {
        UtilityDiag::warning("SkillManager failed to load skill [%s]", skillName.c_str());
        delete skill;
        m_skillMap.erase(skillName);
        return 0;
    }
    return skill;
}

void SkillManager::reloadSkill(const std::string &skillName)
{
    if (!isValidSkillName(skillName))
        return;
    std::unordered_map<std::string, SkillObject *>::const_iterator it = m_skillMap.find(skillName);
    if (it == m_skillMap.end())
        loadSkill(skillName);
    else if (m_skillTable)
        it->second->load(*m_skillTable, skillName);
}

int SkillManager::getXpLimit(const std::string &xpType) const
{
    std::unordered_map<std::string, int>::const_iterator it = m_xpLimitMap.find(xpType);
    if (it == m_xpLimitMap.end())
        return -1;
    return it->second;
}

void SkillManager::initXpLimits()
{
    if (!m_xpLimitTable)
    {
        UtilityDiag::warning("SkillManager::initXpLimits, m_xpLimitTable not initialized");
        return;
    }
    // (the binary's second guard, a null m_xpLimitMap, cannot happen with a value member)
    const int rows = m_xpLimitTable->getNumRows();
    for (int row = 0; row < rows; ++row)
    {
        const std::string &xpType = m_xpLimitTable->getStringValue(0, row);
        if (xpType.empty())
            continue;
        if (xpType == "end")                    // the sentinel row ends the whole load, not just the row
            return;
        const int limit = m_xpLimitTable->getIntValue(1, row);
        m_xpLimitMap.insert(std::make_pair(xpType, limit));    // hash_map::insert: the first row for a type wins
    }
}
