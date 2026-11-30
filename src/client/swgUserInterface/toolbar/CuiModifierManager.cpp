// CuiModifierManager.cpp -- see CuiModifierManager.h.
#include "CuiModifierManager.h"

#include "Crc.h"
#include "DataTable.h"
#include "DataTableManager.h"

#include <map>

namespace
{
    const char *const s_tableName = "datatables/modifiers/modifiers.iff";

    bool s_installed = false;

    typedef std::map<CuiModifierManager::ModId, float> CurrentModifiers;
    typedef std::map<CuiModifierManager::ModId, CuiModifierManager::ModifierInfo *> ModifiersInfo;

    CurrentModifiers *s_currentModifiers = nullptr;
    ModifiersInfo *s_modifiersInfo = nullptr;

    // the modifier tree (is the root): 0x34 byte map nodes in the original, the node value is { std::string name; uint crc; bool valid; map children }
    struct ModifierNode
    {
        ModifierNode() : m_name(), m_crc(0), m_validModifier(false), m_childList() {}
        typedef std::map<CuiModifierManager::ModId, ModifierNode> ChildList;
        std::string m_name;                    // +0x00
        uint32_t m_crc;                        // +0x0c
        bool m_validModifier;                  // +0x10
        ChildList m_childList;                 // +0x14
    };

    ModifierNode s_modifierTree;
    CuiModifierManager::ModIdList s_modifierChildren;

    CuiModifierManager::ModifierAddedTransceiver s_modifierAdded;
    CuiModifierManager::ModifierRemovedTransceiver s_modifierRemoved;
    CuiModifierManager::AllModifiersRemovedTransceiver s_allModifiersRemoved;

    size_t countNodes(const ModifierNode &node)
    {
        size_t n = node.m_childList.size();
        for (ModifierNode::ChildList::const_iterator i = node.m_childList.begin(); i != node.m_childList.end(); ++i)
            n += countNodes(i->second);
        return n;
    }

    // `depth` counts the dots that belong to the parent path.  A name with fewer dots than `depth` is a leaf (valid modifier); otherwise the text before
    // the depth-th dot is a parent node (never valid) and the search continues one level down.  A leaf whose crc is already present keeps the first node (the
    // original prints the tree, which has no output in this build).
    void addModifierNode(ModifierNode &parentNode, const std::string &modifierName, int depth)
    {
        std::string::size_type position = std::string::npos;
        for (int i = 0; i < depth; ++i)
            position = modifierName.find('.', position + 1);

        if (position != std::string::npos)
        {
            const std::string parsedName(modifierName.substr(0, position));
            if (!parsedName.empty())
            {
                ModifierNode modifierNode;
                modifierNode.m_name = parsedName;
                modifierNode.m_crc = Crc::calculate(parsedName.c_str());
                modifierNode.m_validModifier = false;
                std::pair<ModifierNode::ChildList::iterator, bool> result = parentNode.m_childList.insert(std::make_pair(modifierNode.m_crc, modifierNode));
                addModifierNode(result.first->second, modifierName, depth + 1);
            }
        }
        else
        {
            ModifierNode modifierNode;
            modifierNode.m_name = modifierName;
            modifierNode.m_crc = Crc::calculate(modifierName.c_str());
            modifierNode.m_validModifier = true;
            parentNode.m_childList.insert(std::make_pair(modifierNode.m_crc, modifierNode));
        }
    }

    void getModifierNodes(CuiModifierManager::ModId modId, const ModifierNode &parentNode, bool parentFound)
    {
        if (parentFound && parentNode.m_validModifier)
            s_modifierChildren.push_back(parentNode.m_crc);

        for (ModifierNode::ChildList::const_iterator i = parentNode.m_childList.begin(); i != parentNode.m_childList.end(); ++i)
        {
            if (parentFound)
                getModifierNodes(modId, i->second, true);
            else if (i->first == modId)
            {
                // the matching branch is the last one searched
                getModifierNodes(modId, i->second, true);
                break;
            }
            else
                getModifierNodes(modId, i->second, false);
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
const char *const CuiModifierManager::getTableName()
{
    return s_tableName;
}

void CuiModifierManager::install()
{
    if (s_installed)
        return;
    s_currentModifiers = new CurrentModifiers;
    s_modifiersInfo = new ModifiersInfo;
    s_installed = true;
    loadData();
}

void CuiModifierManager::remove()
{
    if (!s_installed)
        return;
    delete s_currentModifiers;
    s_currentModifiers = nullptr;
    if (s_modifiersInfo)
    {
        for (ModifiersInfo::iterator i = s_modifiersInfo->begin(); i != s_modifiersInfo->end(); ++i)
            delete i->second;
    }
    delete s_modifiersInfo;
    s_modifiersInfo = nullptr;
    s_installed = false;
}

bool CuiModifierManager::isInstalled()
{
    return s_installed;
}

// not removed once it is 5 seconds overdue: fcomp [-5.0]; test ah, 0x41; jp keeps it unless it is below or equal to -5 (an unordered NaN is kept).
void CuiModifierManager::update(float deltaTime)
{
    if (!s_installed || !s_currentModifiers)
        return;
    CurrentModifiers::iterator i = s_currentModifiers->begin();
    while (i != s_currentModifiers->end())
    {
        i->second = i->second - deltaTime;
        if (!(i->second <= -5.0f))
            ++i;
        else
        {
            const ModId key = i->first;
            ++i;
            removeModifier(key);
        }
    }
}

// Columns 0..3 of every row: internal (dotted) name, name StringId (canonical "table:text"), description StringId, icon style.
void CuiModifierManager::loadData()
{
    if (!s_installed || !s_modifiersInfo)
        return;
    const DataTable *const fileTable = DataTableManager::getTable(s_tableName, true);
    if (!fileTable)
        return;

    s_modifierTree.m_childList.clear();
    const int numRows = fileTable->getNumRows();
    for (int row = 0; row < numRows; ++row)
    {
        const std::string &modName = fileTable->getStringValue(0, row);
        const std::string &nameId = fileTable->getStringValue(1, row);
        const std::string &descId = fileTable->getStringValue(2, row);
        const std::string &iconStyle = fileTable->getStringValue(3, row);

        const ModId crc = getModId(modName);
        ModifierInfo *const mod = new ModifierInfo;
        mod->m_modId = crc;
        mod->m_name = StringId(nameId);
        mod->m_description = StringId(descId);
        mod->m_iconStyle = iconStyle;
        mod->m_internalName = modName;

        addModifierNode(s_modifierTree, modName, 1);

        // std::map::insert keeps the first of two infos with one crc (the original leaks the second; it is released here)
        if (!s_modifiersInfo->insert(std::make_pair(crc, mod)).second)
            delete mod;
    }
}

void CuiModifierManager::addModifier(ModId modId, float duration)
{
    if (!s_installed || !s_currentModifiers)
        return;
    (*s_currentModifiers)[modId] = duration;
    s_modifierAdded.emitMessage(modId);
}

void CuiModifierManager::removeModifier(ModId modId)
{
    if (!s_installed || !s_currentModifiers)
        return;
    s_currentModifiers->erase(modId);
    s_modifierRemoved.emitMessage(modId);
}

void CuiModifierManager::removeAllModifiers()
{
    if (!s_installed || !s_currentModifiers)
        return;
    s_currentModifiers->clear();
    s_allModifiersRemoved.emitMessage(true);
}

const CuiModifierManager::ModifierInfo *CuiModifierManager::getModifierInfo(ModId modId)
{
    if (!s_installed || !s_modifiersInfo)
        return nullptr;
    ModifiersInfo::const_iterator i = s_modifiersInfo->find(modId);
    return i == s_modifiersInfo->end() ? nullptr : i->second;
}

float CuiModifierManager::getRemainingDuration(ModId modId)
{
    if (!s_installed || !s_currentModifiers)
        return 0.0f;
    CurrentModifiers::const_iterator i = s_currentModifiers->find(modId);
    return i == s_currentModifiers->end() ? 0.0f : i->second;
}

bool CuiModifierManager::isActive(ModId modId)
{
    return s_installed && s_currentModifiers && s_currentModifiers->find(modId) != s_currentModifiers->end();
}

// a plain CRC of the name
CuiModifierManager::ModId CuiModifierManager::getModId(const std::string &internalName)
{
    return Crc::calculate(internalName.c_str());
}

bool CuiModifierManager::getModifierList(ModId modId, ModIdList &modifierChildren)
{
    s_modifierChildren.clear();
    getModifierNodes(modId, s_modifierTree, false);
    modifierChildren = s_modifierChildren;
    return !modifierChildren.empty();
}

bool CuiModifierManager::getCurrentModifiers(CurrentModifierList &out)
{
    out.clear();
    if (!s_installed || !s_currentModifiers)
        return false;
    for (CurrentModifiers::const_iterator i = s_currentModifiers->begin(); i != s_currentModifiers->end(); ++i)
        out.push_back(*i);
    return true;
}

CuiModifierManager::ModifierAddedTransceiver &CuiModifierManager::getModifierAddedTransceiver()
{
    return s_modifierAdded;
}

CuiModifierManager::ModifierRemovedTransceiver &CuiModifierManager::getModifierRemovedTransceiver()
{
    return s_modifierRemoved;
}

CuiModifierManager::AllModifiersRemovedTransceiver &CuiModifierManager::getAllModifiersRemovedTransceiver()
{
    return s_allModifiersRemoved;
}

size_t CuiModifierManager::getInfoCountForTest()
{
    return s_modifiersInfo ? s_modifiersInfo->size() : 0;
}

size_t CuiModifierManager::getTreeNodeCountForTest()
{
    return countNodes(s_modifierTree);
}
