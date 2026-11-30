// QuestManager.cpp -- see QuestManager.h.
#include "QuestManager.h"

#include "CrcStringTable.h"
#include "CrcStrings.h"
#include "DataTableManager.h"
#include "ExitChain.h"

#include <map>
#include <vector>

namespace
{
    struct LessCrcStringPointer
    {
        bool operator()(const CrcString *lhs, const CrcString *rhs) const { return *lhs < *rhs; }
    };

    typedef std::map<const CrcString *, Quest *, LessCrcStringPointer> QuestByName;
    typedef std::map<uint32_t, Quest *> QuestByCrc;

    QuestByName s_questsByName;
    QuestByCrc s_questsByCrc;
    bool s_installed = false;

    const std::string s_questListFileName("misc/quest_crc_string_table.iff");
    const std::string s_summaryTablePrefix("datatables/questlist/");
    const std::string s_taskTablePrefix("datatables/questtask/");

    void removeAtExit() { QuestManager::remove(); }
}

void QuestManager::install()
{
    s_installed = true;
    loadQuests(false);
    ExitChain::add(removeAtExit, "QuestManager::install", 0, false);
}

void QuestManager::loadQuests(bool reload)
{
    CrcStringTable questList(s_questListFileName.c_str());
    std::vector<const char *> names;
    questList.getAllStrings(names);
    for (size_t i = 0; i < names.size(); ++i)
    {
        const std::string name(names[i]);
        if (reload)
        {
            DataTableManager::reloadIfOpen(s_summaryTablePrefix + name + ".iff");
            DataTableManager::reloadIfOpen(s_taskTablePrefix + name + ".iff");
        }
        Quest *const quest = new Quest(ConstCharCrcString(name.c_str()));
        s_questsByCrc.insert(std::make_pair(quest->getId(), quest));
        s_questsByName.insert(std::make_pair(static_cast<const CrcString *>(&quest->getName()), quest));
    }
}

void QuestManager::unloadQuests()
{
    for (QuestByCrc::iterator i = s_questsByCrc.begin(); i != s_questsByCrc.end(); ++i)
        delete i->second;
    s_questsByCrc.clear();
    s_questsByName.clear();
}

void QuestManager::reloadQuests()
{
    unloadQuests();
    loadQuests(true);
}

void QuestManager::remove()
{
    unloadQuests();
    s_installed = false;
}

bool QuestManager::isInstalled() { return s_installed; }

int QuestManager::getNumberOfQuests() { return static_cast<int>(s_questsByCrc.size()); }

const Quest *QuestManager::getQuest(const CrcString &fileName)
{
    QuestByName::const_iterator it = s_questsByName.find(&fileName);
    return it == s_questsByName.end() ? nullptr : it->second;
}

const Quest *QuestManager::getQuest(uint32_t questCrc)
{
    QuestByCrc::const_iterator it = s_questsByCrc.find(questCrc);
    return it == s_questsByCrc.end() ? nullptr : it->second;
}

const Quest *QuestManager::getQuest(const std::string &questName)
{
    const TemporaryCrcString fileName(questName.c_str(), true);
    return getQuest(fileName);
}

std::string QuestManager::getQuestName(uint32_t questCrc)
{
    const Quest *const quest = getQuest(questCrc);
    if (!quest)
        return std::string();
    return std::string(quest->getName().getString());
}
