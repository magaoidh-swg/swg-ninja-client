// CuiConversationMenu.cpp -- see CuiConversationMenu.h.
#include "CuiConversationMenu.h"

#include "CachedNetworkId.h"
#include "CuiConversationManager.h"
#include "CuiDialogsHost.h"
#include "CuiDialogsUtil.h"
#include "CuiManager.h"
#include "CuiMediatorHost.h"
#include "CuiStringIdsUi.h"
#include "Object.h"
#include "Fatal.h"
#include "Transceiver.h"
#include "UIClock.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIPopupMenu.h"
#include "UIText.h"

#include <algorithm>
#include <cstdlib>
#include <string>

namespace
{
    // the pages the menu copies, below the root of the UI
    const char *const cs_pathText = "/Convo.ground.text";
    const char *const cs_pathFrame = "/Convo.ground.frame";
    const char *const cs_pathButtons = "/Convo.ground.buttons";

    float now()
    {
        return CuiMediatorHost::services().getElapsedTime ? CuiMediatorHost::services().getElapsedTime() : 0.0f;
    }

}

CuiConversationMenu::CuiConversationMenu(UIPage &page)
: UIEventCallback(),
  UINotification(),
  m_frame(nullptr),
  m_text(nullptr),
  m_buttons(nullptr),
  m_active(false),
  m_responsesChanged(false),
  m_targetChanged(false),
  m_callback(new MessageDispatch::Callback),
  m_current(),
  m_targetPoint(),
  m_hasPosition(false),
  m_lastTime(0.0f),
  m_canSeeTarget(false)
{
    UIText *const text = dynamic_cast<UIText *>(page.GetObjectFromPath(cs_pathText, TUIText));
    UIPage *const frame = dynamic_cast<UIPage *>(page.GetObjectFromPath(cs_pathFrame, TUIPage));
    UIPopupMenu *const buttons = dynamic_cast<UIPopupMenu *>(page.GetObjectFromPath(cs_pathButtons, TUIPopupMenu));
    if (!text || !frame || !buttons)
        Fatal("CuiConversationMenu: the page does not contain %s, %s and %s", cs_pathText, cs_pathFrame, cs_pathButtons);

    m_text = dynamic_cast<UIText *>(text->DuplicateObject());                           // vtable +0x6c
    m_frame = dynamic_cast<UIPage *>(frame->DuplicateObject());
    m_buttons = dynamic_cast<UIPopupMenu *>(buttons->DuplicateObject());
    m_buttons->SetPopupButtonBehavior(false);
    page.InsertChildAfter(m_text, nullptr);                                             // vtable +0xe8
    page.InsertChildAfter(m_frame, nullptr);
    page.InsertChildAfter(m_buttons, nullptr);
    m_text->Link();                                                                     // vtable +0x68
    m_frame->Link();
    m_buttons->Link();
    m_buttons->SetSelectable(true);                                                     // vtable +0xac
    m_buttons->AddCallback(this);
    m_text->Attach(nullptr);                                                            // vtable +0x10
    m_frame->Attach(nullptr);
    m_buttons->Attach(nullptr);
    setActive(false);

    m_callback->connect(*this, &CuiConversationMenu::onResponsesChanged, static_cast<CuiConversationManager::Messages::ResponsesChanged *>(nullptr));
    m_callback->connect(*this, &CuiConversationMenu::onTargetChanged, static_cast<CuiConversationManager::Messages::TargetChanged *>(nullptr));
    UIClock::gUIClock().ListenPerFrame(this);
}

CuiConversationMenu::~CuiConversationMenu()
{
    UIClock::gUIClock().StopListening(this);
    m_buttons->RemoveCallback(this);
    m_text->Detach(nullptr);                                                            // vtable +0x14
    m_frame->Detach(nullptr);
    m_buttons->Detach(nullptr);
    m_text = nullptr;
    m_frame = nullptr;
    m_buttons = nullptr;
    delete m_callback;                                                                  // removes the two connections
    m_callback = nullptr;
}

bool CuiConversationMenu::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (context == m_buttons && msg.Type == UIMessage::KeyDown && msg.Keystroke == UIMessage::Escape)
    {
        CuiConversationManager::stop();
        return false;
    }
    return true;
}

void CuiConversationMenu::OnPopupMenuSelection(UIWidget *context)
{
    if (context != m_buttons)
        return;
    if (!context->IsA(TUIPopupMenu))
        return;
    const long selected = static_cast<UIPopupMenu *>(context)->GetSelectedIndex();     // +0x14c
    if (selected < 0)
        return;
    if (static_cast<size_t>(selected) >= CuiConversationManager::getResponses().size())
    {
        CuiConversationManager::stop();
        return;
    }
    CuiConversationManager::respond(CuiConversationManager::getTarget().getNetworkId(), static_cast<int>(selected));
}

void CuiConversationMenu::setPresented(bool on)
{
    const bool frameVisible = m_frame->IsVisible();
    const bool newlyShown = on && !frameVisible;
    const bool newlyHidden = !on && frameVisible;
    m_text->SetVisible(m_canSeeTarget && on);                                           // vtable +0xb4 (0xc)
    m_frame->SetVisible(on);                                                            // (8)
    m_buttons->SetVisible(m_canSeeTarget && on);                                        // (0x10)
    if (newlyShown)
    {
        CuiManager::requestPointer(true);
        m_buttons->SetFocus();
    }
    else if (newlyHidden)
        CuiManager::requestPointer(false);
}

void CuiConversationMenu::setActive(bool on)
{
    m_active = on;
    if (!on)
        setPresented(false);
}

void CuiConversationMenu::rebuildButtons()
{
    m_responsesChanged = false;
    m_buttons->ClearItems();
    const CuiConversationManager::StringVector &responses = CuiConversationManager::getResponses();
    for (size_t i = 0; i < responses.size(); ++i)
        m_buttons->AddItem(CuiDialogsUtil::itoa10(static_cast<int>(i)), responses[i]);
    m_buttons->AddItem(std::string("-1"), CuiStringIdsUi::convo_stop_conversing().localize());   // "-1", StringId ui:convo_stop_conversing (this TU's copy, initialiser)
    m_buttons->Link();                                                                  // vtable +0x68
    m_buttons->SetFocus();
}

bool CuiConversationMenu::updatePosition(const void *camera)
{
    if (!m_active)
        return false;
    const NetworkId &target = CuiConversationManager::getTarget().getNetworkId();
    float x1 = 0.0f, y1 = 0.0f, x2 = 0.0f, y2 = 0.0f;
    switch (CuiDialogsHost::get().getConversationAnchor(target, camera, x1, y1, x2, y2))
    {
    case CuiDialogsHost::CAS_noObject:
        Warning("Updating position for a valid CuiConversationMenu, but no object found.");
        m_active = false;
        return false;
    case CuiDialogsHost::CAS_notInWorld:
        return false;
    case CuiDialogsHost::CAS_offScreen:
        m_hasPosition = false;
        setPresented(false);
        return true;
    case CuiDialogsHost::CAS_onScreen:
        break;
    }

    m_targetPoint.x = x1;
    m_targetPoint.y = y1;
    if (!m_hasPosition)
    {
        m_current = m_targetPoint;
        m_hasPosition = true;
    }

    // __ftol of the three projected coordinates
    const int px = static_cast<int>(x1);
    const int py = static_cast<int>(y1);
    const int qy = static_cast<int>(y2);
    int height = qy - py;
    if (height < 0)
        height = -height;
    const int width = (height * 2) / 3;
    m_frame->SetSize(UISize(width, height));                                            // vtable +0x78
    const int frameX = px - m_frame->GetWidth() / 2;
    const int frameY = py;
    m_frame->SetLocation(UIPoint(frameX, frameY), false);

    m_text->SetPreLocalized(true);
    m_text->SetLocalText(CuiConversationManager::getLastMessage());
    CuiDialogsUtil::sizeTextToContent(*m_text);
    m_text->SetLocation(UIPoint(frameX - m_text->GetWidth(), frameY - (m_text->GetHeight() - m_frame->GetHeight()) / 2), false);
    m_buttons->SetLocation(UIPoint(frameX + m_frame->GetWidth(), frameY - (m_buttons->GetHeight() - m_frame->GetHeight()) / 2), false);
    m_hasPosition = true;
    setPresented(true);
    return true;
}

void CuiConversationMenu::Notify(UINotificationServer *, UIBaseObject *, UINotification::Code)
{
    const float time = now();
    if (m_targetChanged)
    {
        m_hasPosition = false;
        m_lastTime = time;
        m_targetChanged = false;
        setActive(CuiConversationManager::getTarget().getValue() != 0);
    }
    if (m_responsesChanged)
        rebuildButtons();
    if (m_active)
    {
        if (m_hasPosition)
        {
            float t = (time - m_lastTime) * 0.5f;
            if (t <= 0.0f)
                t = 0.0f;
            if (t > 1.0f)
                t = 1.0f;
            m_current = interpolate(m_current, m_targetPoint, t);
        }
        m_lastTime = time;
        m_canSeeTarget = CuiDialogsHost::get().canSeeTarget(CuiConversationManager::getTarget().getNetworkId());
    }
}

UIFloatPoint CuiConversationMenu::interpolate(const UIFloatPoint &a, const UIFloatPoint &b, float t)
{
    UIFloatPoint r;
    r.x = static_cast<float>((static_cast<double>(b.x) - static_cast<double>(a.x)) * static_cast<double>(t) + static_cast<double>(a.x));
    r.y = static_cast<float>((static_cast<double>(b.y) - static_cast<double>(a.y)) * static_cast<double>(t) + static_cast<double>(a.y));
    return r;
}
