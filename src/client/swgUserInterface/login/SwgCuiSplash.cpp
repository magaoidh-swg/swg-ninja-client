// SwgCuiSplash.cpp -- see SwgCuiSplash.h.
#include "SwgCuiSplash.h"

#include "CuiMediatorFactory.h"
#include "CuiMediatorHost.h"
#include "CuiMessageBox.h"
#include "SwgCuiLoginConfig.h"
#include "SwgCuiLoginHost.h"
#include "SwgCuiLoginUtil.h"
#include "UIClockNotifier.h"
#include "UIManager.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIText.h"

namespace
{
    SwgCuiLoginHost::Services &host() { return SwgCuiLoginHost::services(); }

    float elapsedTime()
    {
        const CuiMediatorHost::Services &s = CuiMediatorHost::services();
        return s.getElapsedTime ? s.getElapsedTime() : 0.0f;
    }

    float splashSeconds() { return static_cast<float>(SwgCuiLoginConfig::get().splashTimeoutSeconds); }
}

SwgCuiSplash::SwgCuiSplash(UIPage &page)
: CuiMediator("SwgCuiSplash", page),
  UIEventCallback(),
  m_clockListener(*this),
  m_pageIndex(0),
  m_nextTime(0.0f),
  m_finished(false)
{
    m_pages[0] = m_pages[1] = m_pages[2] = nullptr;
    getCodeDataObject(TUIPage, m_pages[0], "0", false);
    getCodeDataObject(TUIPage, m_pages[1], "1", false);
    // the third page depends on the language and SKU: Japanese => "JTLJapan", else the SKU bit 0x10 (Jump to Lightspeed) picks "2withJTL" / "2noJTL"
    const std::string language = host().getLanguage ? host().getLanguage() : std::string();
    const char *thirdPage = "2noJTL";
    if (language == "ja")
        thirdPage = "JTLJapan";
    else if ((host().getGameFeatureBits ? host().getGameFeatureBits() : 0u) & 0x10u)
        thirdPage = "2withJTL";
    getCodeDataObject(TUIPage, m_pages[2], thirdPage, false);
    UIText *versionText = nullptr;
    getCodeDataObject(TUIText, versionText, "textVersion", false);
    versionText->SetPreLocalized(true);
    versionText->SetLocalText(SwgCuiLoginUtil::narrowToUI(host().getVersionString ? host().getVersionString() : std::string()));
}

SwgCuiSplash::~SwgCuiSplash()
{
    m_pages[0] = m_pages[1] = m_pages[2] = nullptr;
    deactivate();
    UIClockNotifier::server().StopListening(&m_clockListener);
}

void SwgCuiSplash::performActivate()
{
    getPage().SetOpacity(1.0f);                                              // *(page + 0x1c) = 1.0f
    m_pages[m_pageIndex]->SetEnabled(false);
    m_pages[m_pageIndex]->SetEnabled(true);
    setPointerInputActive(true);
    setKeyboardInputActive(true);
    setInputToggleActive(false);
    getPage().AddCallback(this);
    UIManager::gUIManager().SetDrawCursor(false);
    m_nextTime = splashSeconds() + elapsedTime();
    UIClockNotifier::server().ListenPerFrame(&m_clockListener);
}

void SwgCuiSplash::performDeactivate()
{
    setPointerInputActive(false);
    setKeyboardInputActive(false);
    setInputToggleActive(false);
    getPage().RemoveCallback(this);
    UIClockNotifier::server().StopListening(&m_clockListener);
}

bool SwgCuiSplash::OnMessage(UIWidget *, const UIMessage &message)
{
    const int type = static_cast<int>(message.Type);
    if (type == 7 || type == 8 || type == 9 || (type > -1 && type < 6))
        m_nextTime = 0.0f;
    return true;
}

void SwgCuiSplash::ClockListener::Notify(UINotificationServer *, UIBaseObject *, Code)
{
    m_owner.tick();
}

void SwgCuiSplash::tick()
{
    const float now = elapsedTime();
    if (CuiMessageBox::getModalMessageBoxCount() != 0)                       // a modal box holds the splash
    {
        m_nextTime = splashSeconds() + now;
        return;
    }
    if (m_nextTime < now)
    {
        ++m_pageIndex;
        m_nextTime = splashSeconds() + now;
        UIPage *const page = m_pageIndex < 3 ? m_pages[m_pageIndex] : m_pages[2];
        page->SetEnabled(m_pageIndex < 3);
    }
    if (2 < m_pageIndex && m_pages[2]->GetOpacity() == 0.0f)
        finish();
}

void SwgCuiSplash::finish()
{
    if (m_finished)
        return;
    m_finished = true;
    deactivate();
    CuiMediatorFactory::deactivate("Backdrop", true);
    if (host().openNextIoWinAfterSplash)
        host().openNextIoWinAfterSplash();                                   // new 0x454 byte object opened by IoWinManager
    else
        SwgCuiLoginHost::reportUnimplemented("SwgCuiSplash::finish: the next IoWin (class) (hook not installed)");
}
