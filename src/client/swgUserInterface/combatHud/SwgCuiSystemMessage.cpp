// SwgCuiSystemMessage.cpp -- see SwgCuiSystemMessage.h.
#include "SwgCuiSystemMessage.h"

#include "ClientTextManager.h"
#include "CombatHudHost.h"
#include "CombatHudUiUtil.h"
#include "CuiSystemMessageManager.h"
#include "UIComposite.h"
#include "UIPage.h"
#include "UIString.h"
#include "UIText.h"

#include <list>
#include <vector>

namespace
{
    const float s_normalDurationScale = 4.0f;
    const float s_newbieHallDurationScale = 6.0f;

    UIWidget *asWidget(UIBaseObject *object)
    {
        return object && object->IsA(TUIWidget) ? static_cast<UIWidget *>(object) : nullptr;
    }
}

SwgCuiSystemMessage::SwgCuiSystemMessage(UIPage &page, int mode)
: CuiMediator("SwgCuiSystemMessage", page),
  m_composite(nullptr),
  m_sampleText(nullptr),
  m_nextTime(0.0f),
  m_callback(new MessageDispatch::Callback),
  m_dirty(false),
  m_mode(mode)
{
    getCodeDataObject(TUIComposite, m_composite, "composite", false);        // type 0x11
    getCodeDataObject(TUIText, m_sampleText, "sampleText", false);           // type 0x23
    if (m_sampleText)
    {
        m_sampleText->SetPreLocalized(false);
        m_sampleText->SetVisible(false);                                     // vtable +0xb4
    }
    if (m_composite)
        m_composite->Clear();                                                // vtable +0xf0

    // OwnedTransceiver<CuiInstantMessageManagerElement const &, SwgCuiSystemMessage, CuiInstantMessageManager::Messages::MessageReceived> with the empty callback:
    // CuiInstantMessageManager is not reconstructed (and the callback does nothing), so there is nothing to connect.
    // OwnedTransceiver<CuiSystemMessageManagerData const &, SwgCuiSystemMessage, CuiSystemMessageManager::Messages::Received>
    m_callback->connect(*this, &SwgCuiSystemMessage::onSystemMessage, static_cast<CuiSystemMessageManager::Messages::Received *>(nullptr));
}

SwgCuiSystemMessage::~SwgCuiSystemMessage()
{
    delete m_callback;                                                       // disconnects both transceivers (the original disconnects them by hand, then deletes the Callback)
    m_callback = nullptr;
    m_composite = nullptr;
    m_sampleText = nullptr;
}

float SwgCuiSystemMessage::displayTime() const
{
    // CuiPreferences::getSystemMessageDuration * (mode 1 ? 6.0 : 4.0): both products are float (fmul dword)
    return CombatHud::getSystemMessageDuration() * (m_mode == M_newbieHall ? s_newbieHallDurationScale : s_normalDurationScale);
}

void SwgCuiSystemMessage::performActivate()
{
    m_dirty = true;
    if (m_composite && !m_composite->GetChildrenRef().empty())
        setIsUpdating(true);
}

void SwgCuiSystemMessage::performDeactivate()
{
    getPage().SetEnabled(false);
    setIsUpdating(false);
}

void SwgCuiSystemMessage::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
    step();
}

void SwgCuiSystemMessage::onSystemMessage(const CuiSystemMessageManagerData &data)
{
    if (!CombatHud::getShowSystemMessages())
        return;
    if (!CombatHud::hasPlayer())
        return;
    if (data.flags & CuiSystemMessageManagerData::F_chatBoxOnly)
        return;
    // the player stands in a cell of the starting hall: only the new-player instance shows the message, otherwise only the normal one
    const bool show = CombatHud::isPlayerInNewbieHall() ? (m_mode == M_newbieHall) : (m_mode == M_normal);
    if (show)
        addMessage(data.translated);                                         // the Unicode::String at Data +0x1c
}

void SwgCuiSystemMessage::addMessage(const Unicode::String &translated)
{
    if (!m_composite || !m_sampleText)
        return;

    const bool wasEmpty = m_composite->GetChildrenRef().empty();
    UIText *const line = static_cast<UIText *>(m_sampleText->DuplicateObject());     // vtable +0x6c
    if (!line)
        return;
    m_composite->AddChild(line);                                             // vtable +0x40
    line->Link();                                                            // vtable +0x68
    line->SetVisible(true);                                                  // vtable +0xb4

    const Unicode::String colored = ClientTextManager::colorAndFilterText(translated, ClientTextManager::TT_systemMessage, CombatHud::isProfanityFiltered());      // type 0xb
    line->SetText(UIString(colored.begin(), colored.end()));
    line->SetWidth(0);                                                       // vtable +0x7c
    CombatHudUi::sizeToContent(*line);
    line->SetOpacity(0.0f);                                                  // +0x1c
    line->SetEnabled(false);
    line->SetEnabled(true);
    line->SetProperty(UIText::PropertyName::TextUnroll, UIString(u"true"));          // SetTextUnroll(true)
    line->SetProperty(UIText::PropertyName::TextUnrollOnce, UIString(u"true"));      // the unroll-once flag
    if (m_composite->GetWidth() < line->GetWidth())                          // composite +0x34 < line +0x34
        line->SetWidth(m_composite->GetWidth());
    line->SetLocation((m_composite->GetWidth() - line->GetWidth()) / 2, line->GetLocation().y, false);     // centred horizontally
    m_composite->Pack();                                                     // vtable +0xec
    CombatHudUi::scrollToBottom(*m_composite);

    if (wasEmpty)
    {
        m_nextTime = displayTime() + CombatHud::getElapsedTime();            // fadd [ebp+8] after the multiply
        setIsUpdating(true);
    }
    else
    {
        // the older lines that scrolled out of the view are dropped
        const int scrollY = m_composite->GetScrollLocation().y;              // composite +0x40
        std::vector<UIBaseObject *> children(m_composite->GetChildrenRef().begin(), m_composite->GetChildrenRef().end());       // vtable +0x50 (a copy of the list)
        bool removed = false;
        for (size_t i = 0; i < children.size(); ++i)
        {
            UIWidget *const widget = asWidget(children[i]);
            if (widget && widget->GetLocation().y < scrollY)                 // [0xc] = +0x30
            {
                m_composite->RemoveChild(widget);                            // vtable +0x44
                removed = true;
            }
        }
        if (removed)
        {
            m_composite->Pack();
            CombatHudUi::scrollToBottom(*m_composite);
        }
    }
    m_dirty = true;
}

void SwgCuiSystemMessage::step()
{
    if (!m_composite)
        return;
    if (m_composite->GetChildrenRef().empty())
    {
        setIsUpdating(false);
        return;
    }

    if (m_dirty)
    {
        // raise this page above its siblings; the parent's focused leaf is kept alive around the move
        UIPage *const parent = dynamic_cast<UIPage *>(getPage().GetParent());
        if (parent)
        {
            UIWidget *const focused = parent->GetFocusedLeafWidget();        // vtable +0xbc
            if (focused)
                focused->Attach(nullptr);                                    // vtable +0x10
            parent->MoveChild(&getPage(), UIBaseObject::Top);                // vtable +100, direction 2
            if (focused)
                focused->Detach(nullptr);                                    // vtable +0x14
        }
        m_dirty = false;
    }

    const float now = CombatHud::getElapsedTime();
    if (m_nextTime < now)
    {
        UIWidget *const first = asWidget(m_composite->GetChildrenRef().front());
        if (!first)
            return;
        if (!first->IsEnabled())
        {
            if (first->GetOpacity() == 0.0f)
            {
                m_composite->RemoveChild(first);                             // vtable +0x44
                if (m_composite->GetChildrenRef().empty())
                    setIsUpdating(false);
                else
                    m_nextTime = displayTime() + now;
                CombatHudUi::scrollToBottom(*m_composite);
                m_composite->Pack();
            }
        }
        else
            first->SetEnabled(false);                                        // starts the fade-out
    }
}
