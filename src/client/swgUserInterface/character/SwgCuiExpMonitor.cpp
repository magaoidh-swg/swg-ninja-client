// SwgCuiExpMonitor.cpp -- see SwgCuiExpMonitor.h.
#include "SwgCuiExpMonitor.h"

#include "CreatureObject.h"
#include "CuiManagersHost.h"
#include "CuiSkillManager.h"
#include "PlayerObject.h"
#include "SkillManager.h"
#include "SkillObject.h"
#include "SwgCuiCharacterHost.h"
#include "SwgCuiCharacterMessages.h"
#include "SwgCuiCharacterUtil.h"
#include "Transceiver.h"
#include "UIBaseObject.h"
#include "UILowerString.h"
#include "UIPage.h"
#include "UIText.h"
#include "UIWidget.h"
#include "Fatal.h"

#include <algorithm>
#include <functional>
#include <map>
#include <vector>

namespace
{
    const char *const cs_unobtainable = "unobtainable";                 // static std::string, initialiser

    typedef std::vector<const SkillObject *> SkillVector;

    // a lower_bound over the pointer-sorted vector: the skill is in the vector
    bool containsSorted(const SkillVector &sorted, const SkillObject *skill)
    {
        SkillVector::const_iterator it = std::lower_bound(sorted.begin(), sorted.end(), skill, std::less<const SkillObject *>());
        return it != sorted.end() && !(skill < *it);
    }
}

SwgCuiExpMonitor::SwgCuiExpMonitor(UIPage &page, int index)
: CuiMediator("SwgCuiExpMonitor", page),
  UIEventCallback(),
  m_comboSkill(nullptr),
  m_textExp(nullptr),
  m_pageBar(nullptr),
  m_callback(new MessageDispatch::Callback),
  m_colorComplete(UIColor::green),
  m_colorDefault(UIColor::yellow),
  m_index(index),
  m_initialized(false)
{
    getCodeDataObject(TUIComboBox, m_comboSkill, "comboSkill", false);
    getCodeDataObject(TUIText, m_textExp, "textExp", true);
    getCodeDataObject(TUIPage, m_pageBar, "pageBar", false);
    if (const UIBaseObject *const codeData = getCodeData())
    {
        codeData->GetPropertyColorOrPalette(UILowerString("colorComplete"), m_colorComplete);
        codeData->GetPropertyColorOrPalette(UILowerString("colorDefault"), m_colorDefault);
    }
    registerMediatorObject(*m_comboSkill, true);
    SwgCuiCharacterHost::get().comboClear(*m_comboSkill);                           // vtable +0xf0
    if (m_textExp)
        m_textExp->SetPreLocalized(true);
    setIsUpdating(true);
}

SwgCuiExpMonitor::~SwgCuiExpMonitor()
{
    delete m_callback;
    m_callback = nullptr;
    m_comboSkill = nullptr;
    m_textExp = nullptr;
    m_pageBar = nullptr;
}

void SwgCuiExpMonitor::update(float deltaTimeSecs)                                  // vtable slot 4; CuiMediator::update is not called
{
    (void)deltaTimeSecs;
    // mov ecx, [creature + 0x608]; test ecx, ecx; jbe -- the node count of the creature's skill set (header +0x604, the tree CreatureObject::hasSkill
    // searches): the monitor waits until the player creature exists AND owns at least one skill (not until its PlayerObject exists)
    CuiManagersHost &game = CuiManagersHost::get();
    if (!game.hasPlayerCreature())
        return;
    std::vector<const SkillObject *> skills;
    game.getPlayerSkills(skills);
    if (!skills.empty())
    {
        if (!m_initialized)
        {
            m_initialized = true;
            rebuildSkillList();
        }
        setIsUpdating(false);
    }
}

void SwgCuiExpMonitor::performActivate()
{
    if (m_textExp)
        SwgCuiCharacterUtil::clearText(*m_textExp);
    m_callback->connect(*this, &SwgCuiExpMonitor::onSkillsChanged, static_cast<CreatureObject::Messages::SkillsChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiExpMonitor::onExperienceChanged, static_cast<SwgCuiCharacterMessages::ExperienceChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiExpMonitor::onPlayerSetup, static_cast<CreatureObject::Messages::PlayerSetup *>(nullptr));
    m_callback->connect(*this, &SwgCuiExpMonitor::onExpMonitorSkillChanged, static_cast<CuiSkillManager::Messages::ExpMonitorSkillChanged *>(nullptr));
    rebuildSkillList();
    updateBar();
}

void SwgCuiExpMonitor::performDeactivate()
{
    m_initialized = false;
    setIsUpdating(true);
    m_callback->disconnect(*this, &SwgCuiExpMonitor::onSkillsChanged, static_cast<CreatureObject::Messages::SkillsChanged *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiExpMonitor::onExperienceChanged, static_cast<SwgCuiCharacterMessages::ExperienceChanged *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiExpMonitor::onPlayerSetup, static_cast<CreatureObject::Messages::PlayerSetup *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiExpMonitor::onExpMonitorSkillChanged, static_cast<CuiSkillManager::Messages::ExpMonitorSkillChanged *>(nullptr));
}

void SwgCuiExpMonitor::OnGenericSelectionChanged(UIWidget *context)
{
    if (context == m_comboSkill)
        updateBar();
}

void SwgCuiExpMonitor::onSkillsChanged(const CreatureObject &creature)
{
    if (CuiManagersHost::get().isPlayer(&creature))                                 // Game::getPlayer
        rebuildSkillList();
}

void SwgCuiExpMonitor::onExperienceChanged(const PlayerObject &player)
{
    if (CuiManagersHost::get().isPlayerObject(&player))                             // Game::getPlayerObject
        updateBar();
}

void SwgCuiExpMonitor::onPlayerSetup(const CreatureObject &creature)
{
    if (CuiManagersHost::get().isPlayer(&creature))
        rebuildSkillList();
}

void SwgCuiExpMonitor::onExpMonitorSkillChanged(const std::pair<int, std::string> &change)
{
    if (change.first == m_index)
        rebuildSkillList();
}

void SwgCuiExpMonitor::rebuildSkillList()
{
    if (!m_initialized)
        return;
    CuiManagersHost &game = CuiManagersHost::get();
    SwgCuiCharacterHost &host = SwgCuiCharacterHost::get();
    if (!game.hasPlayerCreature() || !host.hasPlayerGhost() || !host.playerGhostInitialized())
        return;

    // the skill the combo box shows now; when it has none, the one CuiSkillManager remembers for this monitor
    std::string selected;
    const SkillObject *selectedSkill = nullptr;
    if (!host.comboGetSelectedValue(*m_comboSkill, selected) || selected.empty())
    {
        selected.clear();
        if (const SkillObject *const remembered = CuiSkillManager::getExpMonitorSkillObject(m_index))
            selected = remembered->getSkillName();
    }
    else
    {
        CuiSkillManager::setExpMonitorSkill(m_index, selected);
        selectedSkill = SkillManager::getInstance().getSkill(selected);
    }

    const SkillVector &acquirable = CuiSkillManager::getAcquirableSkills();
    if (selectedSkill && !containsSorted(acquirable, selectedSkill))
    {
        // the selected skill was learned: show the first acquirable skill that requires it
        SkillVector requiring;
        CuiSkillManager::getSkillsRequiring(selectedSkill, requiring);
        for (SkillVector::const_iterator i = requiring.begin(); i != requiring.end(); ++i)
            if (containsSorted(acquirable, *i))
            {
                selected = (*i)->getSkillName();
                break;
            }
    }

    // localized name -> skill name, ordered by the name, one entry per name (the STLport map keeps the first insert of a duplicate key)
    std::map<Unicode::String, std::string> entries;
    for (SkillVector::const_iterator i = acquirable.begin(); i != acquirable.end(); ++i)
    {
        const SkillObject *const skill = *i;
        if (skill && skill->isGodOnly())
            continue;
        if (!skill)
        {
            Warning("SwgCuiExpMonitor null skill");
            continue;
        }
        const SkillObject::ExperiencePair *const experience = skill->getPrerequisiteExperience();
        if (!experience || experience->second.first == 0)
            continue;
        if (experience->first == cs_unobtainable)
            continue;
        Unicode::String localized;
        CuiSkillManager::localizeSkillName(*skill, localized);
        entries.insert(std::make_pair(localized, skill->getSkillName()));
    }

    host.comboClear(*m_comboSkill);
    int selectedIndex = 0;
    int index = 0;
    for (std::map<Unicode::String, std::string>::const_iterator e = entries.begin(); e != entries.end(); ++e, ++index)
    {
        host.comboAddItem(*m_comboSkill, e->first, e->second);
        if (e->second == selected)
            selectedIndex = index;
    }
    host.comboSetSelectedIndex(*m_comboSkill, selectedIndex, true);
    updateBar();
}

void SwgCuiExpMonitor::updateBar()
{
    if (!m_initialized)
        return;

    UIWidget *const barParent = m_pageBar->GetParentWidget();
    const int usableWidth = barParent ? barParent->GetSize().x : 0;                 // +0x34
    m_pageBar->SetWidth(0);
    getPage().SetLocalTooltip(UIString());
    if (m_textExp)
        SwgCuiCharacterUtil::clearText(*m_textExp);

    CuiManagersHost &game = CuiManagersHost::get();
    if (!game.hasPlayerCreature())
        return;
    std::string name;
    if (!SwgCuiCharacterHost::get().comboGetSelectedValue(*m_comboSkill, name))
        return;

    const SkillObject *const skill = SkillManager::getInstance().getSkill(name);
    if (!skill)
    {
        Warning("SwgCuiExpMonitor updateBar null skill [%s]", name.c_str());
        return;
    }
    if (!name.empty())
        CuiSkillManager::setExpMonitorSkill(m_index, name);

    const SkillObject::ExperiencePair *const experience = skill->getPrerequisiteExperience();
    if (!experience)
    {
        Warning("SwgCuiExpMonitor updateBar null exp for skill [%s]", name.c_str());
        return;
    }
    if (experience->first == cs_unobtainable)
        return;
    const int cost = experience->second.first;
    if (cost == 0)
    {
        Warning("SwgCuiExpMonitor updateBar skill [%s] exp [%s] has zero value", name.c_str(), experience->first.c_str());
        return;
    }

    int current = 0;
    if (!game.getPlayerExperience(experience->first, current))
        current = 0;
    if (current < cost)
    {
        m_pageBar->SetWidth(SwgCuiCharacterUtil::ftolMulDiv(usableWidth, current, cost));   // fild width; fimul current; fidiv cost; __ftol
        m_pageBar->SetColor(m_colorDefault, false);
    }
    else
    {
        m_pageBar->SetWidth(usableWidth);
        m_pageBar->SetColor(m_colorComplete, false);
    }

    Unicode::String tooltip;
    CuiSkillManager::formatSkillExpDescription(*skill, tooltip, true, true);
    getPage().SetLocalTooltip(tooltip);
    if (m_textExp)
    {
        Unicode::String expName;
        CuiSkillManager::localizeExpName(experience->first, expName);
        m_textExp->SetLocalText(expName);
    }
}
