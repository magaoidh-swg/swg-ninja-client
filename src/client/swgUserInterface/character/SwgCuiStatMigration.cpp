// SwgCuiStatMigration.cpp -- see SwgCuiStatMigration.h.
#include "SwgCuiStatMigration.h"

#include "CuiMessageBox.h"
#include "Message.h"
#include "MiscServerClientMessages.h"
#include "StringId.h"
#include "SwgCuiCharacterUtil.h"
#include "UIButton.h"
#include "UIPage.h"
#include "UISliderbar.h"
#include "UIText.h"
#include "UnicodeUtils.h"

#include <cstdio>

const char *const SwgCuiStatMigration::MediatorName = "WS_StatMigration";
const char *const SwgCuiStatMigration::PagePath = "/PDA.StatMigration";

namespace
{
    // the code data names of the nine stat pages, in attribute order
    const char *const kStatPages[SwgCuiStatMigration::StatCount] = { "statsHealth", "statsStrength", "statsConstitution", "statsAction", "statsQuickness",
                                                                     "statsStamina", "statsMind", "statsFocus", "statsWillpower" };

    const StringId &useAllPointsStringId()
    {
        static const StringId s_id("ui_charsheet", "statmig_usealltpoints");
        return s_id;
    }

    bool payloadOf(const MessageDispatch::MessageBase &message, Archive::ReadIterator &out)
    {
        typedef MessageDispatch::Message<Archive::ByteStream> PayloadMessage;
        const PayloadMessage *const payload = dynamic_cast<const PayloadMessage *>(&message);
        if (!payload)
            return false;
        out = payload->getValue().begin();
        return true;
    }

    UIText *childText(UIPage *page, const char *name)
    {
        return page ? dynamic_cast<UIText *>(page->GetChild(name)) : nullptr;       // vtable +0x4c, dynamic_cast to UIText
    }
}

SwgCuiStatMigration::Services &SwgCuiStatMigration::services()
{
    static Services s_services;
    return s_services;
}

SwgCuiStatMigration::SwgCuiStatMigration(UIPage &page)
: CuiMediator("SwgCuiStatMigration", page),
  UIEventCallback(),
  m_receiver(*this, &SwgCuiStatMigration::receiveMessage),
  m_stats(),
  m_statPages(),
  m_pointsLeft(0),
  m_pointsLeftText(nullptr),
  m_buttonOk(nullptr),
  m_buttonCancel(nullptr),
  m_limits(),
  m_sliderTargets()
{
    setState(MS_closeable);                                                          // states |= 4
    setState(MS_closeDeactivates);                                                   // states |= 0x4000
    for (int i = 0; i < StatCount; ++i)
    {
        UIPage *statPage = nullptr;
        getCodeDataObject(TUIPage, statPage, kStatPages[i], false);
        m_statPages.push_back(statPage);
    }
    getCodeDataObject(TUIText, m_pointsLeftText, "pointsLeft", false);
    getCodeDataObject(TUIButton, m_buttonOk, "buttonOk", false);
    getCodeDataObject(TUIButton, m_buttonCancel, "buttonCancel", false);
    m_pointsLeft = 0;
    m_stats.assign(StatCount, std::make_pair(0, 0));
    updateFromCreature();                                                            // the original copies creature +0x480 here as well, into both halves
    for (size_t i = 0; i < m_stats.size(); ++i)
        m_stats[i].second = m_stats[i].first;
    if (services().getRacialMinMaxes)
        services().getRacialMinMaxes(m_limits);                                      // the creature's template name, +0xc0
    m_receiver.connectToMessage("StatMigrationTargetsMessage");
}

SwgCuiStatMigration::~SwgCuiStatMigration()
{
    m_receiver.disconnectFromMessage("StatMigrationTargetsMessage");
}

UIWidget *SwgCuiStatMigration::slider(size_t index) const
{
    UIPage *const page = index < m_statPages.size() ? m_statPages[index] : nullptr;
    return page ? dynamic_cast<UISliderbar *>(page->GetChild("stat")) : nullptr;    // vtable +0x4c("stat"), dynamic_cast to UISliderbar
}

void SwgCuiStatMigration::setCreature(const CreatureObject *creature)
{
    if (!creature)
        return;
    if (services().getRacialMinMaxes && services().getRacialMinMaxes(m_limits))
        updateFromCreature();
}

void SwgCuiStatMigration::performActivate()
{
    updateFromCreature();
    if (m_stats.size() != StatCount)
        return;
    for (size_t i = 0; i < StatCount; ++i)
        if (UIWidget *const s = slider(i))
            s->AddCallback(this);
    m_buttonOk->AddCallback(this);
    m_buttonCancel->AddCallback(this);
    if (services().sendPlayerCommand)
        services().sendPlayerCommand("requestStatMigrationData", Unicode::String());   // the player's network id, no parameters
    updatePointsLeft();
    // without a server the window opens at once; otherwise it shows when the targets arrive (receiveMessage)
    if (!(services().isSinglePlayer && services().isSinglePlayer()))
        getPage().SetVisible(false);                                                 // 0: vtable +0xb4(0)
    m_sliderTargets.clear();
    for (size_t i = 0; i < StatCount; ++i)
        m_sliderTargets.push_back(m_stats[i].first);                                 // the current values
}

void SwgCuiStatMigration::performDeactivate()
{
    for (size_t i = 0; i < m_statPages.size(); ++i)
        if (UIWidget *const s = slider(i))
            s->RemoveCallback(this);
    m_buttonOk->RemoveCallback(this);
    m_buttonCancel->RemoveCallback(this);
}

// OK sends the targets and closes when every point is spent, else it says so; Cancel closes
void SwgCuiStatMigration::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonOk)
    {
        if (m_pointsLeft == 0)
        {
            sendTargets();
            deactivate();
            return;
        }
        CuiMessageBox::createInfoBox(useAllPointsStringId().localize(), nullptr, true);
    }
    else if (context == m_buttonCancel)
        deactivate();
}

// a slider moved: the points it takes come from the points left (it stops where they run out); a move the points cannot pay for snaps back
void SwgCuiStatMigration::OnSliderbarChanged(UIWidget *context)
{
    if (m_stats.size() != StatCount || m_sliderTargets.size() < StatCount)
        return;
    for (size_t i = 0; i < StatCount; ++i)
    {
        UISliderbar *const s = static_cast<UISliderbar *>(slider(i));
        if (!s || s != context)
            continue;
        long value = s->GetValue();                                                  // +0x164
        long delta = value - m_sliderTargets[i];
        if (m_pointsLeft < delta && 0 < m_pointsLeft)
        {
            value = m_pointsLeft + m_sliderTargets[i];
            delta = m_pointsLeft;
        }
        else if (m_pointsLeft - delta < 0)
        {
            s->SetValue(m_sliderTargets[i], false);
            return;
        }
        m_pointsLeft -= static_cast<int>(delta);
        m_sliderTargets[i] = static_cast<int>(value);
        m_stats[i].second = static_cast<int>(value);
        updatePointsLeft();
        return;
    }
}

// the server's targets and points left
void SwgCuiStatMigration::receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
{
    if (m_stats.size() != StatCount || !message.isType("StatMigrationTargetsMessage"))
        return;
    Archive::ReadIterator ri;
    if (!payloadOf(message, ri))
        return;
    const StatMigrationTargetsMessage targets(ri);
    const std::vector<int32_t> values = targets.getTargets();
    setTargets(std::vector<int>(values.begin(), values.end()), targets.getPointsLeft());
    getPage().SetVisible(true);                                                      // vtable +0xb4(1)
}

void SwgCuiStatMigration::setTargets(const std::vector<int> &values, int pointsLeft)
{
    for (size_t i = 0; i < StatCount && i < values.size(); ++i)
        m_stats[i].second = values[i];
    m_pointsLeft = pointsLeft;
    m_sliderTargets.clear();
    for (size_t i = 0; i < StatCount; ++i)
        m_sliderTargets.push_back(m_stats[i].second);
    updatePointsLeft();
}

bool SwgCuiStatMigration::hasAllStatWidgets() const
{
    if (m_statPages.size() != StatCount || !m_pointsLeftText || !m_buttonOk || !m_buttonCancel)
        return false;
    for (size_t i = 0; i < StatCount; ++i)
        if (!slider(i) || !childText(m_statPages[i], "current") || !childText(m_statPages[i], "target"))
        {
            UIBaseObject::UIObjectList children;
            if (m_statPages[i])
                m_statPages[i]->GetChildren(children);
            std::string names;
            for (UIBaseObject *child : children)
                names += std::string(" ") + child->GetName() + ":" + child->GetTypeName();
            std::fprintf(stderr, "SwgCuiStatMigration: stat page %d lacks stat/current/target (%d %d %d); children:%s\n", static_cast<int>(i), slider(i) ? 1 : 0,
                         childText(m_statPages[i], "current") ? 1 : 0, childText(m_statPages[i], "target") ? 1 : 0, names.c_str());
            return false;
        }
    return true;
}

void SwgCuiStatMigration::updatePointsLeft()
{
    if (m_pointsLeftText)
        m_pointsLeftText->SetText(SwgCuiCharacterUtil::formatInt("%d", m_pointsLeft));   // _itoa(.., 10)
    updateStats();
}

// per stat the current value, the slider (limits of the species, the target) and the target value
void SwgCuiStatMigration::updateStats()
{
    if (m_stats.size() != StatCount || m_limits.size() != StatCount)
        return;
    for (size_t i = 0; i < StatCount; ++i)
    {
        if (UIText *const current = childText(m_statPages[i], "current"))
            current->SetText(SwgCuiCharacterUtil::formatInt("%d", m_stats[i].first));
        if (UISliderbar *const s = static_cast<UISliderbar *>(slider(i)))
        {
            s->SetUpperLimit(m_limits[i].second, false);
            s->SetLowerLimit(m_limits[i].first, false);
            s->SetValue(m_stats[i].second, false);
        }
        if (UIText *const target = childText(m_statPages[i], "target"))
            target->SetText(SwgCuiCharacterUtil::formatInt("%d", m_stats[i].second));
    }
}

// "requestSetStatMigrationData" with the nine targets and the points left ("%i %i %i %i %i %i %i %i %i %i")
void SwgCuiStatMigration::sendTargets()
{
    if (m_stats.size() != StatCount || !services().sendPlayerCommand)
        return;
    char buffer[1024];
    std::snprintf(buffer, sizeof(buffer), "%i %i %i %i %i %i %i %i %i %i", m_stats[0].second, m_stats[1].second, m_stats[2].second, m_stats[3].second,
                  m_stats[4].second, m_stats[5].second, m_stats[6].second, m_stats[7].second, m_stats[8].second, m_pointsLeft);
    services().sendPlayerCommand("requestSetStatMigrationData", Unicode::narrowToWide(buffer));
}

// the current values are the player's base attributes
void SwgCuiStatMigration::updateFromCreature()
{
    if (m_stats.size() != StatCount || !services().getBaseAttributes)
        return;
    int values[StatCount] = {};
    if (!services().getBaseAttributes(values))
        return;
    for (size_t i = 0; i < StatCount; ++i)
        m_stats[i].first = values[i];
    updatePointsLeft();
}
