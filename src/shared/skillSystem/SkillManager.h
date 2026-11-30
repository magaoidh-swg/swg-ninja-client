// SkillManager.h -- client-side skill tree: lazily loads SkillObjects from datatables/skill/skills.iff and the per-xp-type limits
// from datatables/skill/xp_limits.iff.
//
#ifndef SWG_SHARED_SKILLSYSTEM_SKILLMANAGER_H
#define SWG_SHARED_SKILLSYSTEM_SKILLMANAGER_H

#include <string>
#include <unordered_map>

class DataTable;
class SkillObject;

class SkillManager
{
public:
    static void install();
    static void remove();                           // exit chain callback; deletes the singleton
    static bool isInstalled();
    static SkillManager &getInstance();

    static const char *const skillsTableName;       // "datatables/skill/skills.iff"
    static const char *const xpLimitsTableName;     // "datatables/skill/xp_limits.iff"

    SkillManager();
    virtual ~SkillManager();

    const SkillObject *getSkill(const std::string &skillName);
    void reloadSkill(const std::string &skillName);
    int getXpLimit(const std::string &xpType) const;

    // test support
    size_t getLoadedSkillCount() const { return m_skillMap.size(); }
    const DataTable *getSkillTable() const { return m_skillTable; }
    const DataTable *getXpLimitTable() const { return m_xpLimitTable; }
    const std::unordered_map<std::string, int> &getXpLimitMap() const { return m_xpLimitMap; }
    // read only access to the loaded skills (CuiSkillManager::testSkillSystem / getAvailableSkills iterate the skill map)
    const std::unordered_map<std::string, SkillObject *> &getSkillMap() const { return m_skillMap; }
    static bool isValidSkillName(const std::string &name);           // true for names made only of a-z 0-9 _ -

private:
    SkillObject *loadSkill(const std::string &skillName);
    void initXpLimits();
    void loadRootSkill();

    std::unordered_map<std::string, SkillObject *> m_skillMap;       // +4
    DataTable *m_skillTable;                                         // +8
    std::unordered_map<std::string, int> m_xpLimitMap;               // +0xc
    DataTable *m_xpLimitTable;                                       // +0x10

    SkillManager(const SkillManager &);
    SkillManager &operator=(const SkillManager &);
};

#endif
