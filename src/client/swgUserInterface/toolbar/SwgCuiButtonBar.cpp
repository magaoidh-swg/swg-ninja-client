// SwgCuiButtonBar.cpp -- see SwgCuiButtonBar.h.
#include "SwgCuiButtonBar.h"

#include "CuiMediatorFactory.h"
#include "CuiMediatorHost.h"
#include "CuiSoundManager.h"
#include "StringId.h"
#include "SwgCuiToolbarHost.h"
#include "ToolbarWidgets.h"
#include "UIButton.h"
#include "UIManager.h"
#include "UIMenuContext.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIPopupMenu.h"

namespace
{
    const char *const cs_popupHorizontal = "horizontal";     // static std::string, init
    const char *const cs_popupVertical = "vertical";
    const char *const cs_questJournalWorkspace = "WS_QuestJournal";

    // ui:bb_popup_vertical (init), ui:bb_popup_horizontal (init), ui_inv:inventory_full (init)
    const StringId &sidPopupVertical()
    {
        static const StringId id("ui", "bb_popup_vertical");
        return id;
    }
    const StringId &sidPopupHorizontal()
    {
        static const StringId id("ui", "bb_popup_horizontal");
        return id;
    }
    const StringId &sidInventoryFull()
    {
        static const StringId id("ui_inv", "inventory_full");
        return id;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiButtonBar::SwgCuiButtonBar(UIPage &page)
: CuiMediator("SwgCuiButtonBar", page),
  UIEventCallback(),
  m_communityButton(nullptr),
  m_mailButton(nullptr),
  m_inventoryButton(nullptr),
  m_journalButton(nullptr),
  m_effectorNewMail(nullptr),
  m_effectorInventoryFull(nullptr),
  m_effectorJournalMissionUpdate(nullptr),
  m_effectingNewMail(false),
  m_effectingInventoryFull(false),
  m_journalMissionUpdate(false),
  m_journalMissionCount(0)
{
    getCodeDataObject(TUIButton, m_communityButton, "buttonCommunity", false);
    getCodeDataObject(TUIButton, m_mailButton, "buttonMail", false);
    getCodeDataObject(TUIButton, m_inventoryButton, "buttoninventory", false);
    getCodeDataObject(TUIButton, m_journalButton, "buttonJournal", false);
    m_effectorNewMail = SwgCuiToolbarWidgets::findEffector(*this, "effectorNewMail", false);
    m_effectorInventoryFull = SwgCuiToolbarWidgets::findEffector(*this, "effectorInventoryFull", false);
    m_effectorJournalMissionUpdate = SwgCuiToolbarWidgets::findEffector(*this, "effectorJournalMissionUpdate", false);

    registerMediatorObject(*m_communityButton, true);
    registerMediatorObject(*m_mailButton, true);
    registerMediatorObject(*m_inventoryButton, true);
    registerMediatorObject(*m_journalButton, true);
    getPage().SetContextCapable(true, true);
    registerMediatorObject(getPage(), true);
}

SwgCuiButtonBar::~SwgCuiButtonBar()
{
    m_communityButton = nullptr;
    m_mailButton = nullptr;
    m_inventoryButton = nullptr;
    m_journalButton = nullptr;
    m_effectorNewMail = nullptr;
    m_effectorInventoryFull = nullptr;
    m_effectorJournalMissionUpdate = nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiButtonBar::performActivate()
{
    setIsUpdating(true);
}

void SwgCuiButtonBar::performDeactivate()
{
    setIsUpdating(false);
    SwgCuiToolbarHost::cancelEffector(m_effectorNewMail, m_mailButton);           // the effector +0x98 on the button +0x8c
    SwgCuiToolbarHost::cancelEffector(m_effectorInventoryFull, m_inventoryButton);    // the effector +0x9c on the button +0x90
    m_effectingNewMail = false;                                                   // +0xa4
    m_effectingInventoryFull = false;                                             // +0xa5
    m_journalMissionCount = 0;                                                    // +0xa8
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// stops the inventory-full flash and restores the button to its resting colours
void SwgCuiButtonBar::turnOffInventoryEffector()
{
    SwgCuiToolbarHost::cancelEffector(m_effectorInventoryFull, m_inventoryButton);
    m_inventoryButton->SetColor(UIColor::white, false);
    m_inventoryButton->SetBackgroundColor(UIColor::white);
    m_inventoryButton->SetBackgroundTint(UIColor::white);
    m_effectingInventoryFull = false;
}

void SwgCuiButtonBar::enableJournalEffector(bool enable)
{
    if (enable == m_journalMissionUpdate)
        return;
    m_journalMissionUpdate = enable;
    if (enable)
        SwgCuiToolbarHost::executeEffector(m_effectorJournalMissionUpdate, m_journalButton);
    else
        SwgCuiToolbarHost::cancelEffector(m_effectorJournalMissionUpdate, m_journalButton);
}

// the journal button flashes while the quest count has changed and the journal window has not been opened since
void SwgCuiButtonBar::updateJournalEffector()
{
    SwgCuiToolbarHost::Services &host = SwgCuiToolbarHost::services();
    int count = 0;
    if (host.getQuestCount)
        count = host.getQuestCount();                                           // Game::getConstPlayerObject
    else
        SwgCuiToolbarHost::reportUnimplemented("SwgCuiButtonBar: quest count (Game::getConstPlayerObject / PlayerObject; hook not installed)");

    if (count != m_journalMissionCount)
    {
        m_journalMissionCount = count;
        enableJournalEffector(count > 0);
        return;
    }
    if (m_journalMissionUpdate)
    {
        const CuiMediator *const journal = CuiMediatorFactory::getInWorkspace(cs_questJournalWorkspace, false, false, true);
        if (journal && journal->isEnabled())
            enableJournalEffector(false);
    }
}

void SwgCuiButtonBar::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
    updateJournalEffector();

    SwgCuiToolbarHost::Services &host = SwgCuiToolbarHost::services();
    const bool newMail = host.hasNewMail ? host.hasNewMail() : false;
    if (!host.hasNewMail)
        SwgCuiToolbarHost::reportUnimplemented("SwgCuiButtonBar: CuiPersistentMessageManager::hasNewMail (hook not installed)");

    int currentVolume = 0;
    int totalVolume = 0;
    bool haveInventory = false;
    if (host.getInventoryVolume)
        haveInventory = host.getInventoryVolume(currentVolume, totalVolume);
    else
        SwgCuiToolbarHost::reportUnimplemented("SwgCuiButtonBar: inventory volume (Game::getPlayerCreature, getInventoryObject, "
                                               "ContainerInterface::getVolumeContainer; hook not installed)");

    if (!haveInventory)
    {
        // no player, no inventory or no volume container: the flash stops and nothing else is looked at
        turnOffInventoryEffector();
        return;
    }

    // moving is disabled once the inventory is over its limit by the configured margin: the player is told, except in space where the ship still flies
    const int margin = host.getInventoryOverloadMargin ? host.getInventoryOverloadMargin() : 0;
    if (!host.getInventoryOverloadMargin)
        SwgCuiToolbarHost::reportUnimplemented("SwgCuiButtonBar: inventory overload margin (ConfigClientGame; hook not installed)");
    const bool space = host.isHudSceneTypeSpace ? host.isHudSceneTypeSpace() : false;
    if (margin + totalVolume <= currentVolume && !space)
    {
        if (host.showSystemStatusString)
            host.showSystemStatusString(sidInventoryFull().localize());
        else
            SwgCuiToolbarHost::reportUnimplemented("SwgCuiButtonBar: CuiSystemMessageManager::sendFakeSystemMessage (hook not installed)");
    }

    // new mail
    if (!m_effectingNewMail)
    {
        if (newMail)
        {
            m_effectingNewMail = true;
            SwgCuiToolbarHost::executeEffector(m_effectorNewMail, m_mailButton);
        }
    }
    else if (!newMail)
    {
        SwgCuiToolbarHost::cancelEffector(m_effectorNewMail, m_mailButton);
        m_mailButton->SetColor(UIColor::white, false);
        m_effectingNewMail = false;
    }

    // inventory over its limit (strictly: the margin above only decides the message)
    if (!m_effectingInventoryFull)
    {
        if (totalVolume >= currentVolume)
            return;
        m_effectingInventoryFull = true;
        SwgCuiToolbarHost::executeEffector(m_effectorInventoryFull, m_inventoryButton);
        return;
    }
    if (totalVolume < currentVolume)
        return;
    turnOffInventoryEffector();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// a context request (right click) on the bar's page opens a one item popup that flips the strip between horizontal and vertical
bool SwgCuiButtonBar::OnMessage(UIWidget *context, const UIMessage &msg)
{
    UIPage &page = getPage();
    if (context != &page || msg.Type != UIMessage::ContextRequest)
        return true;

    UIPopupMenu *const popup = UIPopupMenu::CreatePopupMenu(page);               // the page's popup style
    if (!popup)
        return true;                                                             // (the original dereferences the null menu)

    const bool differs = page.GetSize().x != page.GetMaximumSize().x;
    if (differs)
        popup->AddItem(cs_popupHorizontal, sidPopupHorizontal().localize());
    else
        popup->AddItem(cs_popupVertical, sidPopupVertical().localize());

    const UIPoint world = page.GetWorldLocation();
    popup->SetLocation(UIPoint(world.x + msg.MouseCoords.x, world.y + msg.MouseCoords.y), false);
    UIMenuContext::PushContextWidget(popup, 0, true);                            // call, before the AddCallback
    popup->AddCallback(static_cast<UIEventCallback *>(this));
    return false;
}

void SwgCuiButtonBar::OnPopupMenuSelection(UIWidget *context)
{
    UIPage &page = getPage();
    const UIPopupMenu *const popup = dynamic_cast<const UIPopupMenu *>(context);
    const std::string selected = popup ? popup->GetSelectedName() : std::string();
    bool resize = false;
    UISize size;
    if (selected == cs_popupHorizontal)
    {
        size = UISize(page.GetMaximumSize().x, page.GetMinimumSize().y);          // (+0xa4, +0xa0)
        resize = true;
    }
    else if (selected == cs_popupVertical)
    {
        size = UISize(page.GetMinimumSize().x, page.GetMaximumSize().y);          // (+0x9c, +0xa8)
        resize = true;
    }
    if (resize)
    {
        page.SetSize(size);                                                      // vtable +0x78
        CuiSoundManager::play("increment_big");
    }
    if (CuiWorkspaceHost *const workspace = getContainingWorkspace())            // positionMediator(mediator, page location, false)
    {
        const UIPoint pt = page.GetLocation();
        workspace->autoPositionMovingRect(page, UIRect(pt.x, pt.y, pt.x + page.GetSize().x, pt.y + page.GetSize().y), false);
    }
    saveSettings();                                                              // vtable slot 5 of the mediator (0x14)
}
