// SwgCuiSkills2ProfessionList.cpp -- see SwgCuiSkills2ProfessionList.h.
#include "SwgCuiSkills2ProfessionList.h"

#include "CreatureObject.h"
#include "CuiManagersHost.h"
#include "CuiSkillManager.h"
#include "Fatal.h"
#include "PlayerObject.h"
#include "SkillManager.h"
#include "SkillObject.h"
#include "SwgCuiCharacterHost.h"
#include "SwgCuiCharacterMessages.h"
#include "Transceiver.h"
#include "UIBaseObject.h"
#include "UIData.h"
#include "UIDataSourceContainer.h"
#include "UILowerString.h"
#include "UIManager.h"
#include "UIPage.h"
#include "UIWidget.h"

#include <algorithm>
#include <functional>
#include <map>

namespace
{
    typedef std::map<Unicode::String, const SkillObject *> ProfessionMap;

    // lower_bound over the pointer-sorted vector, then the "<=" test the callers make
    bool containsSorted(const std::vector<const SkillObject *> &sorted, const SkillObject *skill)
    {
        std::vector<const SkillObject *>::const_iterator it = std::lower_bound(sorted.begin(), sorted.end(), skill, std::less<const SkillObject *>());
        return it != sorted.end() && !(skill < *it);
    }

    // walks up the parent chain to the profession box
    const SkillObject *findProfession(const SkillObject *skill)
    {
        while (skill)
        {
            if (skill->isProfession())
                return skill;
            skill = skill->getPrevSkill();
        }
        return nullptr;
    }

    // one tree row: a UIDataSourceContainer named after the skill, its LocalText the localized name; `owned` rows get the icon of the
    // player's own professions
    UIDataSourceContainer *makeNode(const Unicode::String &localizedName, const SkillObject &skill, bool owned, const std::string &iconPath, bool colorIndex)
    {
        UIDataSourceContainer *const node = new UIDataSourceContainer;
        node->SetProperty(UILowerString("LocalText"), localizedName);                // vtable +0x2c
        if (colorIndex)
            node->SetPropertyInteger(UILowerString("ColorIndex"), 1);
        node->SetName(skill.getSkillName());
        if (owned)
            node->SetPropertyNarrow(UILowerString("Icon"), iconPath);
        return node;
    }
}

SwgCuiSkills2ProfessionList::SwgCuiSkills2ProfessionList(UIPage &page)
: CuiMediator("SwgCuiSkills2ProfessionList", page),
  UIEventCallback(),
  m_ownedOnly(0),
  m_tree(nullptr),
  m_iconPath(),
  m_callback(new MessageDispatch::Callback)
{
    getCodeDataObject(TUITreeView, m_tree, "tree", false);
    if (UIDataSourceContainer *const container = SwgCuiCharacterHost::get().treeGetContainer(*m_tree))   // *(tree + 0x120)
        container->Clear();                                                         // vtable +0x74

    // the icon the owned professions carry
    if (!getCodeData() || !getCodeData()->GetPropertyNarrow(UILowerString("iconPathMyProfession"), m_iconPath))
        Warning("SwgCuiSkills2ProfessionList code data has no iconPathMyProfession property");
    UIManager &manager = UIManager::gUIManager();
    if (!manager.GetObjectFromPath(m_iconPath.c_str(), TUIImageStyle))
        Warning("SwgCuiSkills2ProfessionList could not find iconPathMyProfession [%s]", m_iconPath.c_str());
    registerMediatorObject(*m_tree, true);
    SwgCuiCharacterHost::get().treeSelectRow(*m_tree, -1);
}

SwgCuiSkills2ProfessionList::~SwgCuiSkills2ProfessionList()
{
    m_tree = nullptr;
    delete m_callback;
    m_callback = nullptr;
}

void SwgCuiSkills2ProfessionList::performActivate()
{
    m_callback->connect(*this, &SwgCuiSkills2ProfessionList::onSkillsChanged, static_cast<CreatureObject::Messages::SkillsChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiSkills2ProfessionList::onJediStateChanged, static_cast<SwgCuiCharacterMessages::JediStateChanged *>(nullptr));
    updateList();
}

void SwgCuiSkills2ProfessionList::performDeactivate()
{
    m_callback->disconnect(*this, &SwgCuiSkills2ProfessionList::onSkillsChanged, static_cast<CreatureObject::Messages::SkillsChanged *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiSkills2ProfessionList::onJediStateChanged, static_cast<SwgCuiCharacterMessages::JediStateChanged *>(nullptr));
}

void SwgCuiSkills2ProfessionList::OnGenericSelectionChanged(UIWidget *context)
{
    if (context == m_tree)
        updateSelection();
}

void SwgCuiSkills2ProfessionList::onSkillsChanged(const CreatureObject &creature)
{
    if (CuiManagersHost::get().isPlayer(&creature))
        updateList();
}

void SwgCuiSkills2ProfessionList::onJediStateChanged(const PlayerObject &player)
{
    if (CuiManagersHost::get().isPlayerObject(&player))
        updateList();
}

void SwgCuiSkills2ProfessionList::setOwnedOnly(bool ownedOnly)
{
    m_ownedOnly = ownedOnly ? 1 : 0;
    updateList();
}

void SwgCuiSkills2ProfessionList::getOwnedProfessions(std::vector<const SkillObject *> &out)
{
    out.clear();
    std::vector<const SkillObject *> skills;
    CuiManagersHost::get().getPlayerSkills(skills);
    for (std::vector<const SkillObject *>::const_iterator i = skills.begin(); i != skills.end(); ++i)
    {
        const SkillObject *const parent = *i ? (*i)->getPrevSkill() : nullptr;
        if (parent && parent->isProfession())
            out.push_back(parent);
    }
    std::sort(out.begin(), out.end(), std::less<const SkillObject *>());            // introsort + insertion sort
    out.erase(std::unique(out.begin(), out.end()), out.end());
}

void SwgCuiSkills2ProfessionList::updateList()
{
    CuiManagersHost &game = CuiManagersHost::get();
    SwgCuiCharacterHost &host = SwgCuiCharacterHost::get();
    UIDataSourceContainer *const container = host.treeGetContainer(*m_tree);        // *(tree + 0x120)

    // the creature and its PlayerObject (the jedi state decides which professions are open to the player)
    if (!game.hasPlayerCreature() || !host.hasPlayerGhost())
        return;
    const int jediState = game.getPlayerJediState();
    std::vector<const SkillObject *> ownedProfessions;
    getOwnedProfessions(ownedProfessions);

    ProfessionMap singleChain;
    ProfessionMap others;
    const std::unordered_map<std::string, SkillObject *> &skills = SkillManager::getInstance().getSkillMap();
    for (std::unordered_map<std::string, SkillObject *>::const_iterator s = skills.begin(); s != skills.end(); ++s)
    {
        const SkillObject *const skill = s->second;
        if (!skill)
        {
            Warning("SwgCuiSkills2ProfessionList error skill [%s] null", s->first.c_str());
            continue;
        }
        if (!CuiSkillManager::isJediStateEligible(jediState, static_cast<unsigned>(skill->getJediStateRequired())))
            continue;
        if (skill->isHidden() || !skill->isProfession())
            continue;
        if (m_ownedOnly == 1 && !containsSorted(ownedProfessions, skill))
            continue;

        Unicode::String name;
        CuiSkillManager::localizeSkillName(*skill, name);

        // a profession whose boxes all lead back to it (no box requires a skill of another profession) is listed in the first group
        bool single = true;
        const SkillObject::SkillVector &boxes = skill->getNextSkillBoxes();
        for (SkillObject::SkillVector::const_iterator b = boxes.begin(); b != boxes.end() && single; ++b)
        {
            const SkillObject *const box = *b;
            if (box->getNextSkillBoxes().empty())
            {
                const SkillObject::SkillVector &prerequisites = box->getPrerequisiteSkills();
                for (SkillObject::SkillVector::const_iterator p = prerequisites.begin(); p != prerequisites.end(); ++p)
                    if (findProfession(*p) != skill)
                    {
                        single = false;
                        break;
                    }
            }
        }
        (single ? singleChain : others).insert(std::make_pair(name, skill));
    }

    if (container)
        container->Attach(nullptr);                                                 // vtable +0x10
    host.treeSetContainer(*m_tree, nullptr, true);
    if (container)
        container->Clear();                                                         // vtable +0x74

    UIDataSourceContainer *last = nullptr;
    for (ProfessionMap::const_iterator i = singleChain.begin(); i != singleChain.end(); ++i)
    {
        last = makeNode(i->first, *i->second, containsSorted(ownedProfessions, i->second), m_iconPath, true);
        if (container)
            container->AddChild(last);                                              // vtable +0x40
    }
    if (last)
        last->SetPropertyBoolean(UILowerString("Underline"), true);
    for (ProfessionMap::const_iterator i = others.begin(); i != others.end(); ++i)
    {
        UIDataSourceContainer *const node = makeNode(i->first, *i->second, containsSorted(ownedProfessions, i->second), m_iconPath, false);
        if (container)
            container->AddChild(node);
    }

    host.treeSetContainer(*m_tree, container, true);
    if (container)
        container->Detach(nullptr);                                                 // vtable +0x14
    if (host.treeGetSelectedRow(*m_tree) < 0)
        host.treeSelectRow(*m_tree, 0);
    updateSelection();
}

void SwgCuiSkills2ProfessionList::updateSelection()
{
    SwgCuiCharacterHost &host = SwgCuiCharacterHost::get();
    const int row = host.treeGetSelectedRow(*m_tree);
    if (UIBaseObject *const node = host.treeGetNodeAt(*m_tree, row))
    {
        CuiSkillManager::setSelectedProfession(node->GetName());
        return;
    }
    CuiSkillManager::setSelectedProfession(std::string());
    CuiSkillManager::setSelectedSkill(std::string());
}
