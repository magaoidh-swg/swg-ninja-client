// SwgCuiCombatQueue.cpp -- see SwgCuiCombatQueue.h.
#include "SwgCuiCombatQueue.h"

#include "Command.h"
#include "CombatHudUiUtil.h"
#include "LocalizationManager.h"
#include "StringId.h"
#include "UIButton.h"
#include "UIImage.h"
#include "UIManager.h"
#include "UIMenuContext.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIPopupMenu.h"
#include "UIPopupMenuStyle.h"
#include "UIText.h"
#include "UnicodeUtils.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <list>
#include <vector>

const char *const SwgCuiCombatQueue::ActionCollapse = "combatQueueCollapse";
const char *const SwgCuiCombatQueue::ActionExpand = "combatQueueExpand";
const char *const SwgCuiCombatQueue::ActionClear = "clearCombatQueue";
const char *const SwgCuiCombatQueue::PopupItemClear = "combatQueue_clear";
const char *const SwgCuiCombatQueue::PopupItemLabel = "Dump";

namespace
{
    // the sequence ids of the commands in the client command queue that go to the combat queue window, in map order
    void collectQueuedCommandIds(std::vector<uint32_t> &ids)
    {
        const ClientCommandQueue::EntryMap &entries = ClientCommandQueue::get();
        for (ClientCommandQueue::EntryMap::const_iterator it = entries.begin(); it != entries.end(); ++it)
        {
            const Command *const command = it->second.m_command;
            if (command && command->m_addToCombatQueue)                                    // the byte at Command +0x84
                ids.push_back(it->first);
        }
    }

    UIWidget *asWidget(UIBaseObject *object)
    {
        return object && object->IsA(TUIWidget) ? static_cast<UIWidget *>(object) : nullptr;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
bool SwgCuiCombatQueue::SwgCuiCombatQueueAction::performAction(const std::string &id, const Unicode::String &)
{
    if (id == ActionCollapse)
    {
        m_owner.setVisibleFlag(false);
        return true;
    }
    if (id == ActionExpand)
    {
        m_owner.setVisibleFlag(true);
        return true;
    }
    if (id == ActionClear)
    {
        SwgCuiCombatQueue::clearQueue();
        return true;
    }
    return false;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiCombatQueue::SwgCuiCombatQueue(UIPage &page)
: CuiMediator("SwgCuiCombatQueue", page),
  UIEventCallback(),
  m_volumePage(nullptr),
  m_sampleItem(nullptr),
  m_buttonClear(nullptr),
  m_buttonPeace(nullptr),
  m_targetNameText(nullptr),
  m_stringAttack(),
  m_stringAttack2(),
  m_action(nullptr),
  m_lastTarget(CombatHud::InvalidObjectId),
  m_callback(new MessageDispatch::Callback),
  m_itemCount(0),
  m_visibleFlag(true),
  m_cooldowns()
{
    getCodeDataObject(TUIVolumePage, m_volumePage, "VolumePage", false);                   // type 0x27
    getCodeDataObject(TUIPage, m_sampleItem, "SampleItem", false);                         // type 0x19
    getCodeDataObject(TUIButton, m_buttonClear, "ClearButton", false);                     // type 0xe
    getCodeDataObject(TUIButton, m_buttonPeace, "PeaceAttackButton", false);
    getCodeDataObject(TUIText, m_targetNameText, "TargetNameText", false);                 // type 0x23
    if (m_targetNameText)
        m_targetNameText->SetPreLocalized(true);
    getCodeDataString("stringAttack", m_stringAttack);
    getCodeDataString("stringAttack", m_stringAttack2);
    if (m_sampleItem)
        m_sampleItem->SetVisible(false);                                                   // vtable +0xb4
    if (m_volumePage)
        m_volumePage->Clear();                                                             // vtable +0xf0
    page.SetEnabled(false);                                                                // the page's SetEnabled

    m_action = new SwgCuiCombatQueueAction(*this);                                         // vptr

    // OwnedTransceiver<pair<uint, ClientCommandQueueEntry const *>, SwgCuiCombatQueue, ClientCommandQueue::Messages::Added>
    m_callback->connect(*this, &SwgCuiCombatQueue::onCommandAdded, static_cast<ClientCommandQueue::Messages::Added *>(nullptr));
    // OwnedTransceiver<ClientCommandQueue::Messages::Removing::Payload const &, SwgCuiCombatQueue, ...::Removing>
    m_callback->connect(*this, &SwgCuiCombatQueue::onCommandRemoving, static_cast<ClientCommandQueue::Messages::Removing *>(nullptr));
    // OwnedTransceiver<CreatureObject const &, SwgCuiCombatQueue, CreatureObject::Messages::StatesChanged>
    m_callback->connect(*this, &SwgCuiCombatQueue::onStatesChanged, static_cast<CreatureObject::Messages::StatesChanged *>(nullptr));

    CombatHud::addAction(ActionCollapse, m_action);
    CombatHud::addAction(ActionExpand, m_action);
    CombatHud::addAction(ActionClear, m_action);
}

SwgCuiCombatQueue::~SwgCuiCombatQueue()
{
    deactivate();
    CombatHud::removeAction(m_action);
    delete m_action;
    m_action = nullptr;
    m_volumePage = nullptr;
    m_sampleItem = nullptr;
    m_buttonClear = nullptr;
    m_buttonPeace = nullptr;
    m_targetNameText = nullptr;
    delete m_callback;                                                                     // disconnects the three transceivers
    m_callback = nullptr;
    m_cooldowns.clear();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiCombatQueue::performActivate()
{
    if (m_buttonClear)
        m_buttonClear->AddCallback(this);
    if (m_buttonPeace)
        m_buttonPeace->AddCallback(this);
    rebuildFromQueue();
    setIsUpdating(true);
    updateVisibility();
}

void SwgCuiCombatQueue::performDeactivate()
{
    if (m_buttonClear)
        m_buttonClear->RemoveCallback(this);
    if (m_buttonPeace)
        m_buttonPeace->RemoveCallback(this);
    m_cooldowns.clear();
    setIsUpdating(false);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
UIPage *SwgCuiCombatQueue::getFreeItem()
{
    if (!m_volumePage || !m_sampleItem)
        return nullptr;
    // the hidden item that is last in the list is reused (the list copy is walked from the back)
    UIBaseObject::UIObjectList children;
    m_volumePage->GetChildren(children);                                                   // vtable +0x50
    for (UIBaseObject::UIObjectList::reverse_iterator it = children.rbegin(); it != children.rend(); ++it)
    {
        UIWidget *const widget = asWidget(*it);
        if (widget && !widget->IsVisible())                                                // (flags +0x7c) & 1 == 0
        {
            widget->SetVisible(true);                                                      // vtable +0xb4
            return static_cast<UIPage *>(widget);
        }
    }
    UIPage *const item = static_cast<UIPage *>(m_sampleItem->DuplicateObject());           // vtable +0x6c
    if (!item)
        return nullptr;
    m_volumePage->InsertChildAfter(item, nullptr);                                         // vtable +0xe8 (at the front)
    item->SetVisible(true);
    item->Link();                                                                          // vtable +0x68
    return item;
}

UIPage *SwgCuiCombatQueue::findItem(uint32_t sequenceId)
{
    if (!m_volumePage)
        return nullptr;
    UIBaseObject::UIObjectList children;
    m_volumePage->GetChildren(children);
    // walked from the back; the visible items form the end of the list, the first hidden one ends the search
    for (UIBaseObject::UIObjectList::reverse_iterator it = children.rbegin(); it != children.rend(); ++it)
    {
        UIWidget *const widget = asWidget(*it);
        if (!widget || !widget->IsVisible())
            return nullptr;
        if (static_cast<uint32_t>(std::atoi(widget->GetName().c_str())) == sequenceId)
            return static_cast<UIPage *>(widget);
    }
    return nullptr;
}

void SwgCuiCombatQueue::populateItem(UIPage &item, uint32_t sequenceId, const ClientCommandQueue::Entry *entry)
{
    UIText *const nameText = dynamic_cast<UIText *>(item.GetObjectFromPath("NameText", TUIText));
    UIImage *const icon = dynamic_cast<UIImage *>(item.GetObjectFromPath("Icon", TUIImage));
    const Command *const command = entry ? entry->m_command : nullptr;
    if (!command)
    {
        if (nameText)
            nameText->SetText(UIUnicode::narrowToWide("ERRORRRRR"));                       // the original really shows this
    }
    else
    {
        if (icon)
            CombatHud::setCommandIcon(*icon, std::string("/") + command->m_commandName);   // CuiDragInfo type 2, "/" + name -> CuiIconManager
        if (nameText)
        {
            Unicode::String localized;
            if (LocalizationManager::isInstalled() && StringId("cmd_n", Unicode::toLower(command->m_commandName)).localize(localized))      // lower case key
                nameText->SetText(UIString(localized.begin(), localized.end()));
            else
                nameText->SetText(UIUnicode::narrowToWide(command->m_commandName));
        }
    }
    char buffer[32];
    _snprintf(buffer, sizeof(buffer), "%u", static_cast<unsigned int>(sequenceId));        // the item is named after the sequence id
    buffer[sizeof(buffer) - 1] = 0;
    item.SetName(buffer);
    item.SetOpacity(0.0f);                                                                 // +0x1c
    item.SetEnabled(false);
    item.SetEnabled(true);
    item.SetColor(UIColor::white, false);
}

UIPage *SwgCuiCombatQueue::addItem(uint32_t sequenceId, const ClientCommandQueue::Entry *entry)
{
    UIPage *const item = getFreeItem();
    if (item)
        populateItem(*item, sequenceId, entry);
    ++m_itemCount;                                                                         // +0xd0
    return item;
}

void SwgCuiCombatQueue::rebuildFromQueue()
{
    m_itemCount = 0;
    if (m_volumePage)
    {
        UIBaseObject::UIObjectList children;
        m_volumePage->GetChildren(children);
        for (UIBaseObject::UIObjectList::iterator it = children.begin(); it != children.end(); ++it)
            if (UIWidget *const widget = asWidget(*it))
                widget->SetVisible(false);                                                 // vtable +0xb4
    }

    std::vector<uint32_t> ids;
    collectQueuedCommandIds(ids);
    for (size_t i = 0; i < ids.size(); ++i)
    {
        const ClientCommandQueue::Entry *const entry = ClientCommandQueue::findEntry(ids[i]);
        if (!entry)
        {
            std::fprintf(stderr, "WARNING: Bad sequence id %u\n", static_cast<unsigned int>(ids[i]));        // Warning("Bad sequence id %d")
            continue;
        }
        if (UIPage *const item = addItem(ids[i], entry))
            item->SetOpacity(1.0f);
    }
    if (m_volumePage)
    {
        m_volumePage->Pack();                                                              // vtable +0xec
        CombatHudUi::scrollToBottom(*m_volumePage);
    }
}

void SwgCuiCombatQueue::clearQueue()
{
    std::vector<uint32_t> ids;
    collectQueuedCommandIds(ids);
    for (size_t i = 0; i < ids.size(); ++i)
        ClientCommandQueue::removeCommand(ids[i]);
}

void SwgCuiCombatQueue::updateVisibility()
{
    CombatHud::ObjectId ignored = CombatHud::InvalidObjectId;
    const bool engaged = CombatHud::getIntendedTargetAndCombat(ignored);                   // the player creature
    if (!m_visibleFlag || !engaged)
    {
        if (isActive())
            deactivate();
    }
    else if (!isActive())
        activate(nullptr);
}

void SwgCuiCombatQueue::setVisibleFlag(bool visible)
{
    m_visibleFlag = visible;
    updateVisibility();
}

void SwgCuiCombatQueue::updateTargetName()
{
    if (!CombatHud::hasPlayer())
        return;
    const CombatHud::ObjectId target = CombatHud::getPlayerPrimaryDefender();              // the first defender of the player (+0x2fc)
    if (target != m_lastTarget)
    {
        m_lastTarget = target;
        Unicode::String name = CombatHud::getObjectLocalizedName(target);                  // ClientObject::getLocalizedName
        if (!name.empty())
        {
            // std::string::rfind('/') (find over reverse iterators): the text is cut from the last '/' on
            const size_t slash = name.rfind(static_cast<Unicode::String::value_type>('/'));
            if (slash != Unicode::String::npos)
                name = name.substr(slash);
        }
        if (m_targetNameText)
            m_targetNameText->SetLocalText(UIString(name.begin(), name.end()));
    }
    updateVisibility();
}

void SwgCuiCombatQueue::setCooldown(uint32_t sequenceId, float waitTime)
{
    if (!findItem(sequenceId))
        return;
    m_cooldowns[sequenceId] = Cooldown(waitTime, waitTime);                                // lower_bound + insert, then both floats are stored
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiCombatQueue::onCommandAdded(const ClientCommandQueue::Messages::Added::Payload &payload)
{
    const ClientCommandQueue::Entry *const entry = payload.second;
    if (!entry)
        return;
    const Command *const command = entry->m_command;
    if (!command || !command->m_addToCombatQueue)
        return;
    if (!isActive())
    {
        activate(nullptr);                                                                 // performActivate rebuilds the whole list
        return;
    }

    // the view follows new commands only while it shows the end of the list
    bool atEnd = false;
    if (m_volumePage)
    {
        UISize extent(0, 0);
        m_volumePage->GetScrollExtent(extent);                                             // vtable +0x8c
        atEnd = (m_volumePage->GetScrollLocation().y + m_volumePage->GetSize().y == extent.y);       // +0x40 + +0x38 == extent.y
    }
    addItem(payload.first, entry);
    if (m_volumePage)
    {
        m_volumePage->Pack();
        if (atEnd)
            CombatHudUi::scrollToBottom(*m_volumePage);
    }
}

void SwgCuiCombatQueue::onCommandRemoving(const ClientCommandQueue::Messages::Removing::Payload &payload)
{
    if (!payload.commandEntry)
        return;
    if (!isActive())
    {
        activate(nullptr);
        if (!isActive())
            return;
    }
    setCooldown(payload.sequenceId, payload.waitTime);                                     // seq, entry, waitTime
}

void SwgCuiCombatQueue::onStatesChanged(const CreatureObject &creature)
{
    if (CombatHud::isPlayerCreature(&creature))                                            // param_1 == Game::getPlayer()
        updateVisibility();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiCombatQueue::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
    for (CooldownMap::iterator it = m_cooldowns.begin(); it != m_cooldowns.end();)
    {
        Cooldown &cooldown = it->second;
        cooldown.remaining -= deltaTimeSecs;                                               // +0x18
        UIPage *const item = findItem(it->first);
        if (!item)
        {
            it = m_cooldowns.erase(it);
            continue;
        }
        if (cooldown.remaining < 0.0f)
        {
            item->SetVisible(false);                                                       // vtable +0xb4
            if (m_volumePage)
                m_volumePage->MoveChild(item, UIBaseObject::Top);                          // vtable +100, direction 2
            --m_itemCount;
            it = m_cooldowns.erase(it);
            continue;
        }
        if (cooldown.total != 0.0f)
        {
            UIManager::gUIManager().CancelEffectorsFor(item, false, TUIColorEffector);
            item->SetOpacity(cooldown.remaining / cooldown.total);                         // item +0x1c
            item->SetColor(UIColor::yellow, false);
        }
        ++it;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
bool SwgCuiCombatQueue::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (msg.Type != UIMessage::ContextRequest)                                             // *param_2 == 0x16
        return true;
    if (!m_volumePage || !context || (context != m_volumePage && context->GetParent() != m_volumePage))
        return true;

    UIPage &page = getPage();
    UIPopupMenu *const popup = new UIPopupMenu(&page);                                     // operator new(0x178)
    UIBaseObject *popupStyle = nullptr;                                                    // UIWidget::FindPopupStyle
    for (const UIWidget *w = &page; w && !popupStyle; w = w->GetParentWidget())
        popupStyle = w->GetPopupStyle();
    popup->SetStyle(static_cast<UIPopupMenuStyle *>(popupStyle));
    popup->AddItem(PopupItemClear, std::string(PopupItemLabel));                           // menu, "combatQueue_clear", "Dump"
    const UIPoint world = context->GetWorldLocation();
    popup->SetLocation(UIPoint(world.x + msg.MouseCoords.x, world.y + msg.MouseCoords.y), false);
    popup->AddCallback(this);
    UIMenuContext::PushContextWidget(popup, 0, true);
    return false;
}

void SwgCuiCombatQueue::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonClear)
        clearQueue();
    else if (context == m_buttonPeace)
        CombatHud::enqueuePeaceCommand();
}

void SwgCuiCombatQueue::OnPopupMenuSelection(UIWidget *context)
{
    if (context)
        context->IsA(TUIPopupMenu);                                                        // (**(code **)*param_1)(0x1a): the result is not used
}
