// SwgCuiTargets.cpp -- see SwgCuiTargets.h.
#include "SwgCuiTargets.h"

#include "CuiWorkspaceIcon.h"
#include "Fatal.h"
#include "UIButton.h"
#include "UIPage.h"
#include "UIWidget.h"

const char *const SwgCuiTargets::ActionCollapse = "combatQueueCollapse";
const char *const SwgCuiTargets::ActionExpand = "combatQueueExpand";

SwgCuiTargets::SwgCuiTargets(UIPage &page)
: CuiMediator("SwgCuiTargets", page),
  UIEventCallback(),
  m_action(nullptr),
  m_status(nullptr),
  m_buttonCollapse(nullptr),
  m_buttonExpand(nullptr),
  m_pageToggle(nullptr),
  m_isSpace(CombatHud::isSpace()),
  m_workspaceIcon(nullptr)
{
    // the workspace icon: 32 x 32 at (64, 0) on a faint black background
    m_workspaceIcon = new CuiWorkspaceIcon(this);                               // operator new(0x148)
    m_workspaceIcon->SetName("TargetsIcon");
    m_workspaceIcon->SetSize(UISize(0x20, 0x20));                               // vtable +0x78
    m_workspaceIcon->SetBackgroundColor(UIColor(0, 0, 0, 0x32));               // alpha is kept, the colour is (0, 0, 0)
    m_workspaceIcon->SetLocation(0x40, 0, false);
    setIcon(m_workspaceIcon, m_workspaceIcon);

    getCodeDataObject(TUIButton, m_buttonCollapse, "buttoncollapse", false);    // type 0xe
    getCodeDataObject(TUIButton, m_buttonExpand, "buttonexpand", false);
    getCodeDataObject(TUIPage, m_pageToggle, "pagetoggle", false);              // type 0x19
    UIPage *statusPage = nullptr;
    getCodeDataObject(TUIPage, statusPage, "pagestatus", false);                // type 0x19
    if (statusPage)
    {
        m_status = CombatHud::createStatusPanel(m_isSpace, *statusPage);
        if (m_status)
        {
            if (m_status->getMediator())
                m_status->getMediator()->fetch();
            m_status->setFullStatus(true);                                      // vtable +0x4c
        }
    }
    m_action = new SwgCuiTargetsAction(*this);                                  // vptr
    if (m_buttonCollapse)
        registerMediatorObject(*m_buttonCollapse, true);
    if (m_buttonExpand)
        registerMediatorObject(*m_buttonExpand, true);
}

SwgCuiTargets::~SwgCuiTargets()
{
    CombatHud::removeAction(m_action);                                          // never added, so the action manager ignores it
    delete m_action;
    m_action = nullptr;
    if (m_status && m_status->getMediator())
        m_status->getMediator()->release();
    m_status = nullptr;
    m_buttonCollapse = nullptr;
    m_buttonExpand = nullptr;
    m_pageToggle = nullptr;
}

void SwgCuiTargets::performActivate()
{
    if (m_status && m_status->getMediator())
        m_status->getMediator()->activate(nullptr);
    setIsUpdating(true);
    update(0.0f);                                                               // vtable +0x10
}

void SwgCuiTargets::performDeactivate()
{
    if (m_status && m_status->getMediator())
        m_status->getMediator()->deactivate();
    setIsUpdating(false);
}

void SwgCuiTargets::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
    if (!CombatHud::hasPlayerCreature())
        return;

    // the toggle page is enabled while the player has an intended target or is in combat
    CombatHud::ObjectId intended = CombatHud::InvalidObjectId;
    const bool engaged = CombatHud::getIntendedTargetAndCombat(intended);
    if (m_pageToggle)
        m_pageToggle->SetEnabled(engaged);

    // follow the creature's look-at target
    const CombatHud::ObjectId lookAt = CombatHud::getPlayerLookAtTarget();      // CreatureObject +0x598
    const CombatHud::ObjectId statusTarget = m_status ? m_status->getTargetId() : CombatHud::InvalidObjectId;      // vtable +0x38
    if (lookAt != statusTarget && lookAt != CombatHud::InvalidObjectId)
    {
        const CombatHud::ObjectFacts facts = CombatHud::getObjectFacts(lookAt);
        if (facts.exists && facts.isTangible && m_status)
            m_status->setTarget(lookAt);                                        // vtable +0x34, with the TangibleObject
    }

    UIPage &page = getPage();
    if (lookAt == CombatHud::InvalidObjectId)                                   // the CachedNetworkId equals cms_invalid
    {
        if (page.IsVisible())
            page.SetVisible(false);                                             // vtable +0xb4
        return;
    }
    if (!page.IsVisible())
        page.SetVisible(true);

    // the bars are shown for living creatures and for tangible objects that have hit points, never for invulnerable ones
    const CombatHud::ObjectFacts facts = CombatHud::getObjectFacts(lookAt);
    if (facts.exists && facts.isTangible && !facts.invulnerable)
    {
        const bool showBars = facts.isCreature ? !facts.isDead : facts.hasMaxHitPoints;
        if (showBars)
        {
            if (m_status)
            {
                m_status->setBarsVisible(true, true, true);                     // vtable +0x54
                m_status->updateNow();                                          // vtable +0x10 (0.0f)
            }
            return;
        }
    }
    if (m_status)
        m_status->setBarsVisible(false, false, false);
}

void SwgCuiTargets::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonCollapse)
    {
        CombatHud::performAction(ActionCollapse);
        if (m_buttonCollapse)
            m_buttonCollapse->SetVisible(false);                                // vtable +0xb4
        if (m_buttonExpand)
            m_buttonExpand->SetVisible(true);
        return;
    }
    if (context == m_buttonExpand)
    {
        CombatHud::performAction(ActionExpand);
        if (m_buttonExpand)
            m_buttonExpand->SetVisible(false);
        if (m_buttonCollapse)
            m_buttonCollapse->SetVisible(true);
    }
}
