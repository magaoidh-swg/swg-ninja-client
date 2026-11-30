// CuiWorkspace.cpp -- see CuiWorkspace.h.  Every function carries its address.
#include "CuiWorkspace.h"

#include "CuiIoWin.h"
#include "CuiManager.h"
#include "CuiWorkspaceGlassPane.h"
#include "CuiWorkspaceIcon.h"
#include "Fatal.h"
#include "Message.h"
#include "UIClock.h"
#include "UIManager.h"
#include "UIOpacityEffector.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIWidget.h"

#include <cstdint>

namespace
{
    // the CRT idiom `(x ^ (x >> 31)) - (x >> 31)` the original inlines for abs() (INT_MIN stays negative)
    int32_t iabs(int32_t x)
    {
        const uint32_t s = static_cast<uint32_t>(x >> 31);
        return static_cast<int32_t>((static_cast<uint32_t>(x) ^ s) - s);
    }

    int32_t imin(int32_t a, int32_t b) { return b < a ? b : a; }
    int32_t imax(int32_t a, int32_t b) { return a < b ? b : a; }

    const char *const POINTER_INPUT_TOGGLED_NAME = CuiIoWin::Messages::POINTER_INPUT_TOGGLED;

    // the radial-menu hack flag of the CuiIoWin (+0x34); the original dereferences CuiManager::getIoWin() unchecked
    bool radialMenuActiveHack()
    {
        const CuiIoWin *const ioWin = CuiManager::getIoWin();
        return ioWin && ioWin->getRadialMenuActiveHack();
    }

    // pointer input is active, and either toggled on or no radial menu is up
    bool pointerVisibleForMediators()
    {
        if (!CuiManager::getPointerInputActive())
            return false;
        if (!CuiManager::getPointerToggledOn() && radialMenuActiveHack())
            return false;
        return true;
    }
}

CuiWorkspace *CuiWorkspace::ms_gameWorkspace = nullptr;

// ------------------------------------------------------------------------------------------------------------------------------------------------------
// CuiWorkspaceGlassPane
const UIColor CuiWorkspaceGlassPane::FillColor(50, 0, 20, 100);

CuiWorkspaceGlassPane::CuiWorkspaceGlassPane(UIPage &page)
    : UIWidget()
{
    SetName("GlassPane");
    UIWidget::SetSize(page.GetSize());
    UIWidget::SetProperty(UIWidget::PropertyName::PackSize, UIUnicode::narrowToWide("1,1"));
    UIWidget::SetProperty(UIWidget::PropertyName::GetsInput, UIUnicode::narrowToWide("false"));
    page.AddChild(this);
    page.MoveChild(this, UIBaseObject::Bottom);
}

void CuiWorkspaceGlassPane::Render(UICanvas &canvas) const
{
    for (std::vector<UIRect>::const_iterator it = m_rects.begin(); it != m_rects.end(); ++it)
        canvas.ClearTo(FillColor, *it);
    m_rects.clear();
}

// ------------------------------------------------------------------------------------------------------------------------------------------------------
CuiWorkspace::Hooks &CuiWorkspace::hooks()
{
    static Hooks s_hooks;
    return s_hooks;
}

// UIOpacityEffector::SetTargetOpacity on the effector the HUD handed over (the original calls it without a type test)
void CuiWorkspace::setOpacityEffectorTarget(UIBaseObject &effector, float opacity)
{
    if (effector.IsA(TUIOpacityEffector))
        static_cast<UIOpacityEffector &>(effector).SetTargetOpacity(opacity);
}

void CuiWorkspace::reportMissingHook(const char *what)
{
    CuiMediatorHost::reportUnimplemented(what);
}

CuiWorkspace::CuiWorkspace(UIPage &page, bool toggleMediatorsEnabled)
    : MessageDispatch::Receiver(),
      m_enabled(false),
      m_page(page),
      m_glassPane(nullptr),
      m_toggleMediatorsEnabled(toggleMediatorsEnabled),
      m_raiseMediator(nullptr),
      m_defaultOpacityEnabled(1.0f),
      m_defaultOpacityDisabled(1.0f),
      m_opacityEffectorEnabled(nullptr),
      m_opacityEffectorDisabled(nullptr),
      m_iteratingEnabledStates(false),
      m_glowFocused(nullptr),
      m_mediatorFocused(nullptr)
{
    m_glassPane = new CuiWorkspaceGlassPane(page);

    m_page.Attach(nullptr);
    connectToMessage(POINTER_INPUT_TOGGLED_NAME);

    m_glowFocused = dynamic_cast<UIWidget *>(page.GetObjectFromPath("glowFocused", TUIWidget));
    if (m_glowFocused)
    {
        m_glowFocused->Attach(nullptr);
        m_glowFocused->SetVisible(false);
    }

    UIClock::gUIClock().ListenPerFrame(this);
}

// the deleting destructor is the compiler's
CuiWorkspace::~CuiWorkspace()
{
    UIClock::gUIClock().StopListening(this);
    setEffectors(nullptr, nullptr);

    for (std::set<CuiMediator *>::iterator it = m_mediators.begin(); it != m_mediators.end(); ++it)
    {
        CuiMediator *const mediator = *it;
        mediator->getPage().RemoveCallback(this);
        if (mediator->getContainingWorkspace() == asHost())
            mediator->setContainingWorkspace(nullptr);
        mediator->release();
    }

    if (m_mediatorFocused)
    {
        m_mediatorFocused->release();
        m_mediatorFocused = nullptr;
    }
    if (m_raiseMediator)
    {
        m_raiseMediator->release();
        m_raiseMediator = nullptr;
    }
    if (m_glowFocused)
    {
        m_glowFocused->Detach(nullptr);
        m_glowFocused->SetVisible(false);
    }
    m_page.Detach(nullptr);
    m_mediators.clear();

    for (std::map<UIWidget *, CuiMediator *>::iterator it = m_iconMediatorMap.begin(); it != m_iconMediatorMap.end(); ++it)
    {
        it->first->RemoveCallback(this);
        it->first->Detach(nullptr);
    }
    m_iconMediatorMap.clear();
    m_iconAnimations.clear();
    m_glassPane = nullptr;      // the glass pane is owned by the page (it was added as a child)

    if (ms_gameWorkspace == this)
        ms_gameWorkspace = nullptr;     // not in the original (the owner clears it); a dangling game workspace would outlive the object
}

// ------------------------------------------------------------------------------------------------------------------------------------------------------
void CuiWorkspace::updateMediatorEnabledStates(bool force)
{
    bool pointerVisible;
    if (!m_enabled || !CuiManager::getPointerInputActive() || (!CuiManager::getPointerToggledOn() && radialMenuActiveHack()))
        pointerVisible = false;
    else
        pointerVisible = true;

    m_iteratingEnabledStates = true;
    if (force || pointerVisible)
    {
        for (std::set<CuiMediator *>::iterator it = m_mediators.begin(); it != m_mediators.end(); ++it)
        {
            CuiMediator *const mediator = *it;
            const unsigned int states = mediator->getStates();
            if ((states & CuiMediator::MS_wasVisible) != 0 && (states & CuiMediator::MS_closeNextFrame) == 0 &&
                (pointerVisible || (force && (states & CuiMediator::MS_stickyVisible) != 0)))
                mediator->activate();
            if (m_toggleMediatorsEnabled)
                mediator->setEnabled(pointerVisible);
        }
    }
    else
    {
        for (std::set<CuiMediator *>::iterator it = m_mediators.begin(); it != m_mediators.end(); ++it)
        {
            CuiMediator *const mediator = *it;
            const unsigned int states = mediator->getStates();
            if ((!m_enabled || (states & CuiMediator::MS_stickyVisible) == 0) && (states & CuiMediator::MS_active) != 0)
            {
                mediator->deactivate();
                mediator->setWasVisible(true);
            }
            if (m_toggleMediatorsEnabled)
                mediator->setEnabled(false);
        }
    }
    m_iteratingEnabledStates = false;
}

void CuiWorkspace::receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
{
    if (message.isType(POINTER_INPUT_TOGGLED_NAME) && !radialMenuActiveHack())
        updateMediatorEnabledStates(false);
}

void CuiWorkspace::addMediator(CuiMediator &mediator)
{
    UIPage &mediatorPage = mediator.getPage();
    if (mediatorPage.GetParent() != &m_page)
    {
        mediatorPage.Attach(nullptr);
        if (mediatorPage.GetParent())
            mediatorPage.GetParent()->RemoveChild(&mediatorPage);
        m_page.InsertChildAfter(&mediatorPage, nullptr);
        mediatorPage.Link();
        mediatorPage.Pack();
        mediatorPage.Detach(nullptr);
    }

    m_mediators.insert(&mediator);
    mediator.setContainingWorkspace(asHost());
    mediator.getPage().AddCallback(this);
    mediator.getPage().SetTabRoot(true);
    mediator.fetch();

    if (m_toggleMediatorsEnabled)
        mediator.setEnabled(pointerVisibleForMediators());

    if (mediatorPage.IsEnabled())
        mediatorPage.SetOpacity(m_defaultOpacityEnabled);
    else
        mediatorPage.SetOpacity(m_defaultOpacityDisabled);

    if (m_opacityEffectorEnabled)
    {
        if (hooks().cancelEffectorsFor)
            hooks().cancelEffectorsFor(mediatorPage);
        else
            UIManager::gUIManager().CancelEffectorsFor(&mediatorPage, false, TUIEffector);
        mediatorPage.SetPropertyNarrow(UIWidget::PropertyName::OnEnableEffector, m_opacityEffectorEnabled->GetFullPath());
    }
    if (m_opacityEffectorDisabled)
    {
        if (hooks().cancelEffectorsFor)
            hooks().cancelEffectorsFor(mediatorPage);
        else
            UIManager::gUIManager().CancelEffectorsFor(&mediatorPage, false, TUIEffector);
        mediatorPage.SetPropertyNarrow(UIWidget::PropertyName::OnDisableEffector, m_opacityEffectorDisabled->GetFullPath());
    }

    mediatorPage.SetPropertyBoolean(UIWidget::PropertyName::TextOpacityRelativeApply, true);
    mediatorPage.SetPropertyFloat(UIWidget::PropertyName::TextOpacityRelativeMin, 1.0f);
}

void CuiWorkspace::removeMediator(CuiMediator &mediator)
{
    for (std::map<UIWidget *, CuiMediator *>::iterator it = m_iconMediatorMap.begin(); it != m_iconMediatorMap.end();)
    {
        if (it->second == &mediator)
        {
            it->first->RemoveCallback(this);
            it->first->Detach(nullptr);
            m_iconMediatorMap.erase(it++);
        }
        else
            ++it;
    }

    if (m_raiseMediator == &mediator)
    {
        m_raiseMediator->release();
        m_raiseMediator = nullptr;
    }
    if (m_mediatorFocused == &mediator)
    {
        m_mediatorFocused->release();
        m_mediatorFocused = nullptr;
    }

    m_mediators.erase(&mediator);
    mediator.getPage().RemoveCallback(this);
    mediator.setContainingWorkspace(nullptr);
    mediator.release();
    updateGlow();
}

bool CuiWorkspace::iconifyMediator(CuiMediator &mediator)
{
    if (!hasMediator(mediator))
        return false;
    if (!mediator.isIconifiable())
        return false;

    CuiWorkspaceIcon *const icon = dynamic_cast<CuiWorkspaceIcon *>(mediator.getIcon());
    if (!icon)
    {
        Warning("Mediator has no icon, can't be minimized.");
        return false;
    }

    if (!icon->GetParent())
        m_page.AddChild(icon);
    else if (icon->GetParent() != &m_page)
    {
        icon->Attach(nullptr);
        icon->GetParent()->RemoveChild(icon);
        m_page.AddChild(icon);
        icon->Detach(nullptr);
    }

    icon->setWorkspace(this);
    icon->SetVisible(true);
    mediator.getPage().SetVisible(false);
    icon->AddCallback(this);
    mediator.setIconified(true);

    const bool inserted = m_iconMediatorMap.insert(std::make_pair(static_cast<UIWidget *>(icon), &mediator)).second;
    if (inserted)
        icon->Attach(nullptr);

    m_iconAnimations.push_back(IconAnimation(mediator.getPage().GetRect(), icon->GetRect()));
    return true;
}

void CuiWorkspace::updateGlowRect() const
{
    if (m_glowFocused && m_mediatorFocused)
    {
        if (m_mediatorFocused->getShowFocusedGlowRect())
        {
            m_glowFocused->SetVisible(true);
            const UIPage &focusedPage = m_mediatorFocused->getPage();
            m_glowFocused->SetSize(UISize(focusedPage.GetSize().x + 4, focusedPage.GetSize().y + 4));
            m_glowFocused->SetLocation(UIPoint(focusedPage.GetLocation().x - 2, focusedPage.GetLocation().y - 2), false);
        }
        else
            m_glowFocused->SetVisible(false);
    }
}

void CuiWorkspace::updateGlow()
{
    if (m_mediatorFocused)
    {
        m_mediatorFocused->release();
        m_mediatorFocused = nullptr;
    }

    const UIBaseObject::UIObjectList &children = m_page.GetChildrenRef();
    for (UIBaseObject::UIObjectList::const_iterator it = children.begin(); it != children.end(); ++it)
    {
        UIBaseObject *const object = *it;
        if (!object->IsA(TUIPage))
            continue;
        UIPage *const page = static_cast<UIPage *>(object);
        if (!page->IsVisible())
            continue;
        CuiMediator *const mediator = findMediatorByPage(*page);
        if (!mediator || (mediator->getStates() & CuiMediator::MS_active) == 0 || (mediator->getStates() & CuiMediator::MS_stickyVisible) != 0)
            continue;

        bool popupHelp = false;
        if (hooks().isPopupHelpMediator)
            popupHelp = hooks().isPopupHelpMediator(*mediator);
        else
            reportMissingHook("CuiWorkspace::updateGlow: the CuiPopupHelp type test (RTTI of CuiPopupHelp) needs the CuiPopupHelp package");
        if (popupHelp)
            continue;

        m_mediatorFocused = mediator;
        mediator->fetch();
        if (!m_glowFocused)
            return;
        UIBaseObject *const parent = mediator->getPage().GetParent();
        if (parent && parent->IsA(TUIPage))
        {
            updateGlowRect();
            m_glowFocused->GetParent()->RemoveChild(m_glowFocused);
            static_cast<UIPage *>(parent)->InsertChildAfter(m_glowFocused, &mediator->getPage());
        }
        else
            m_glowFocused->SetVisible(false);
        return;
    }

    if (m_glowFocused)
        m_glowFocused->SetVisible(false);
}

void CuiWorkspace::Notify(UINotificationServer *, UIBaseObject *, UINotification::Code)
{
    if (m_raiseMediator)
    {
        UIBaseObject *const parent = m_raiseMediator->getPage().GetParent();
        if (parent && parent == &m_page)
        {
            m_page.MoveChild(&m_raiseMediator->getPage(), UIBaseObject::Top);
            m_raiseMediator->raisePopupHelp();
        }
        m_raiseMediator->getPage().SetFocus();
        m_raiseMediator->release();
        m_raiseMediator = nullptr;
        updateGlow();
    }

    for (std::vector<IconAnimation>::iterator it = m_iconAnimations.begin(); it != m_iconAnimations.end();)
    {
        IconAnimation &anim = *it;
        const UIScalar dLeft = (anim.endRect.left - anim.curRect.left) / 3;
        const UIScalar dTop = (anim.endRect.top - anim.curRect.top) / 3;
        const UIScalar dRight = (anim.endRect.right - anim.curRect.right) / 3;
        const UIScalar dBottom = (anim.endRect.bottom - anim.curRect.bottom) / 3;

        if (dLeft == 0 && dRight == 0 && dTop == 0 && dBottom == 0)
        {
            m_glassPane->pushRect(anim.curRect);        // one last frame
            it = m_iconAnimations.erase(it);
        }
        else
        {
            anim.curRect.left += dLeft;
            anim.curRect.right += dRight;
            anim.curRect.top += dTop;
            anim.curRect.bottom += dBottom;
            m_glassPane->pushRect(anim.curRect);
            ++it;
        }
    }
}

void CuiWorkspace::moveIcon(CuiWorkspaceIcon &icon, const UIPoint &pos)
{
    const UIScalar width = m_page.GetSize().x;
    const UIScalar height = m_page.GetSize().y;
    // fild h; fidiv w; fimul x; __ftol  (the CRT leaves the x87 in 53 bit precision, so double arithmetic is exact)
    const UIScalar xSlope = UIFtol(static_cast<double>(height) / static_cast<double>(width) * static_cast<double>(pos.x));
    const UIScalar heightMinusXSlope = height - xSlope;
    const UIScalar iconW = icon.GetSize().x;
    const UIScalar iconH = icon.GetSize().y;

    UIScalar x = imax(imin(pos.x, width - iconW), 0);
    UIScalar y = imax(imin(pos.y, height - iconH), 0);

    if (y > xSlope)
    {
        if (y <= heightMinusXSlope)
            x = 0;
        else
            y = height - iconH;
    }
    else
    {
        if (y <= heightMinusXSlope)
            y = 0;
        else
            x = width - iconW;
    }

    x = (x / iconW) * iconW;
    y = (y / iconH) * iconH;
    icon.SetLocation(UIPoint(x, y), false);
}

void CuiWorkspace::setGameWorkspace(CuiWorkspace *workspace)
{
    ms_gameWorkspace = workspace;
    // the original's callers read the global; CuiMediatorFactory / CuiMediator / the data driven page manager reach it through the mediator
    // host service, which therefore points at the global for good as soon as a game workspace has been set (SwgCuiHud's constructor)
    installHostBridge();
}
CuiWorkspace *CuiWorkspace::getGameWorkspace() { return ms_gameWorkspace; }

void CuiWorkspace::installHostBridge()
{
    CuiMediatorHost::services().getGameWorkspace = []() -> CuiWorkspaceHost * { return CuiWorkspace::getGameWorkspace(); };
}

void CuiWorkspace::restoreFromIcon(UIWidget *icon, CuiMediator &mediator)
{
    if (!icon)
    {
        UIWidget *const mediatorIcon = mediator.getIcon();
        if (m_iconMediatorMap.find(mediatorIcon) != m_iconMediatorMap.end() && mediatorIcon)
            icon = mediatorIcon;
        else
            icon = nullptr;
    }
    if (icon)
    {
        icon->SetVisible(false);
        icon->RemoveCallback(this);
    }
    mediator.setIconified(false);
    mediator.deactivate();
    mediator.activate();
}

bool CuiWorkspace::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (context->GetParent() == &m_page)
    {
        if (msg.Type == UIMessage::LeftMouseDown || msg.Type == UIMessage::MiddleMouseDown || msg.Type == UIMessage::RightMouseDown)
        {
            UIPage *const page = dynamic_cast<UIPage *>(context);
            if (page)
            {
                if (m_raiseMediator)
                    m_raiseMediator->release();
                m_raiseMediator = findMediatorByPage(*page);
                if (m_raiseMediator)
                    m_raiseMediator->fetch();
            }
        }
        return true;
    }

    if (msg.Type == UIMessage::LeftMouseDoubleClick)
    {
        const std::map<UIWidget *, CuiMediator *>::iterator it = m_iconMediatorMap.find(context);
        if (it != m_iconMediatorMap.end())
        {
            restoreFromIcon(it->first, *it->second);
            return false;
        }
    }
    return true;
}

UIRect CuiWorkspace::findClosestWidgetEdges(const UIWidget *context, const UIRect &targetRect) const
{
    const UISize &workspaceSize = m_page.GetSize();
    UIRect closest(0, 0, workspaceSize.x, workspaceSize.y);

    for (std::set<CuiMediator *>::const_iterator it = m_mediators.begin(); it != m_mediators.end(); ++it)
    {
        const UIPage &page = (*it)->getPage();
        if (!page.IsVisible() || !page.GetsInput() || (page.GetSize().x == workspaceSize.x && page.GetSize().y == workspaceSize.y) || &page == context)
            continue;

        const UIRect rect = page.GetRect();
        if ((rect.left < targetRect.right && rect.right > targetRect.left) || (rect.right > targetRect.left && rect.left < targetRect.right))
        {
            if (closest.top < rect.bottom && iabs(rect.bottom - targetRect.top) < iabs(closest.top - targetRect.top))
                closest.top = rect.bottom;
            if (rect.top < closest.bottom && iabs(rect.top - targetRect.bottom) < iabs(closest.bottom - targetRect.bottom))
                closest.bottom = rect.top;
        }
        if ((rect.top < targetRect.bottom && rect.bottom > targetRect.top) || (rect.bottom > targetRect.top && rect.top < targetRect.bottom))
        {
            if (closest.left < rect.right && iabs(rect.right - targetRect.left) < iabs(closest.left - targetRect.left))
                closest.left = rect.right;
            if (rect.left < closest.right && iabs(rect.left - targetRect.right) < iabs(closest.right - targetRect.right))
                closest.right = rect.left;
        }
    }
    return closest;
}

UIRect CuiWorkspace::pushRectToWindowEdges(const UIRect &target, const UIRect &edges) const
{
    UIScalar top = target.top;
    UIScalar bottom = target.bottom;
    UIScalar right = target.right;
    UIScalar left = target.left;

    if (iabs(right - edges.right) < EdgeAttractionThreshold)
    {
        left += edges.right - right;
        right = edges.right;
    }
    if (iabs(left - edges.left) < EdgeAttractionThreshold)
    {
        right += edges.left - left;
        left = edges.left;
    }
    if (iabs(bottom - edges.bottom) < EdgeAttractionThreshold)
    {
        top += edges.bottom - bottom;
        bottom = edges.bottom;
    }
    if (iabs(top - edges.top) < EdgeAttractionThreshold)
    {
        bottom += edges.top - top;
        top = edges.top;
    }

    const UIScalar workspaceW = m_page.GetSize().x;
    if (workspaceW - 0x10 <= right)
    {
        left += workspaceW - right;
        right = workspaceW;
    }
    const UIScalar workspaceH = m_page.GetSize().y;
    if (workspaceH - 0x10 <= bottom)
    {
        top += workspaceH - bottom;
        bottom = workspaceH;
    }
    if (left < 0x10)
    {
        right -= left;
        left = 0;
    }
    if (top < 0x10)
    {
        bottom -= top;
        top = 0;
    }
    return UIRect(left, top, right, bottom);
}

UIRect CuiWorkspace::autoPositionMovingRect(UIWidget *context, const UIRect &targetRect, bool squash) const
{
    const UIRect closest = findClosestWidgetEdges(context, targetRect);
    const UIRect pushed = pushRectToWindowEdges(targetRect, closest);

    UIRect result;
    if (!squash)
        result = pushed;
    else
    {
        result.left = pushed.left < targetRect.left ? targetRect.left : pushed.left;
        result.top = pushed.top < targetRect.top ? targetRect.top : pushed.top;
        result.right = targetRect.right < pushed.right ? targetRect.right : pushed.right;
        result.bottom = targetRect.bottom < pushed.bottom ? targetRect.bottom : pushed.bottom;
    }

    if (context)
    {
        context->SetRect(result);
        // the widget may have taken a larger rect than asked for (its minimum size): shift that rect so it keeps its bottom-right corner, then move a negative
        // origin back to 0
        UIRect actual(context->GetLocation().x, context->GetLocation().y, context->GetLocation().x + context->GetSize().x, context->GetLocation().y + context->GetSize().y);
        if (result.Width() < actual.Width())
        {
            const UIScalar excess = actual.Width() - result.Width();
            actual.left -= excess;
            actual.right -= excess;
        }
        if (result.Height() < actual.Height())
        {
            const UIScalar excess = actual.Height() - result.Height();
            actual.top -= excess;
            actual.bottom -= excess;
        }
        if (actual.left < 0)
        {
            const UIScalar before = actual.left;
            actual.left = 0;
            actual.right -= before;
        }
        if (actual.top < 0)
        {
            const UIScalar before = actual.top;
            actual.top = 0;
            actual.bottom -= before;
        }
        context->SetRect(actual);
        if (m_mediatorFocused && &m_mediatorFocused->getPage() == context)
            updateGlowRect();
    }
    return result;
}

// through the CuiWorkspaceHost interface (the CuiMediator caller ignores the result)
void CuiWorkspace::autoPositionMovingRect(UIWidget &page, const UIRect &rect, bool squash)
{
    autoPositionMovingRect(&page, rect, squash);
}

void CuiWorkspace::OnWidgetRectChanging(UIWidget *context, UIRect &targetRect)
{
    if (context->GetSize().x == targetRect.Width() && context->GetSize().y == targetRect.Height())
        targetRect = autoPositionMovingRect(context, targetRect, false);
}

void CuiWorkspace::OnWidgetRectChanged(UIWidget *context)
{
    if (m_mediatorFocused && &m_mediatorFocused->getPage() == context)
    {
        updateGlowRect();
        m_mediatorFocused->saveSettings();
        return;
    }
    if (context->IsA(TUIPage))
    {
        CuiMediator *const mediator = findMediatorByPage(*static_cast<UIPage *>(context));
        if (mediator)
            mediator->saveSettings();
    }
}

void CuiWorkspace::restore(CuiMediator &mediator)
{
    if (!mediator.restore())
    {
        const UIRect rect = mediator.getRestoreRect();
        mediator.getPage().SetRect(rect);
    }
}

void CuiWorkspace::maximize(CuiMediator &mediator)
{
    if (!mediator.isMaximizable())
        return;
    if (!mediator.maximize())
    {
        mediator.getPage().SetSize(m_page.GetSize());
        mediator.getPage().SetLocation(UIPoint::zero, false);
    }
}

void CuiWorkspace::close(CuiMediator &mediator)
{
    if (!mediator.isCloseable())
        return;
    if (!mediator.close())
    {
        if (mediator.isCloseDeactivates())
        {
            mediator.deactivate();
            return;
        }
        UIWidget *const parent = dynamic_cast<UIWidget *>(mediator.getPage().GetParent());
        if (parent)
            parent->RemoveChild(&mediator.getPage());
        removeMediator(mediator);
    }
}

void CuiWorkspace::setEnabled(bool b)
{
    m_enabled = b;
    updateMediatorEnabledStates(b);
}

void CuiWorkspace::cancelFocusForMediator(const CuiMediator &mediator)
{
    if (m_raiseMediator == &mediator)
    {
        m_raiseMediator->release();
        m_raiseMediator = nullptr;
    }
}

void CuiWorkspace::focusMediator(CuiMediator &mediator, bool b)
{
    if (mediator.getPage().GetParent() != &m_page)
    {
        Warning("don't do that");
        return;
    }
    if (!b)
        return;

    for (std::set<CuiMediator *>::const_iterator it = m_mediators.begin(); it != m_mediators.end(); ++it)
        if (*it != &mediator)
            focusMediator(**it, false);

    if (hooks().releaseMouseLock)
        hooks().releaseMouseLock(m_page);
    else
        reportMissingHook("CuiWorkspace::focusMediator: UIPage::ReleaseMouseLock is not reconstructed (UIPage input dispatch)");

    mediator.fetch();
    if (m_raiseMediator)
        m_raiseMediator->release();
    m_raiseMediator = &mediator;
    mediator.getPage().SetFocus();
}

bool CuiWorkspace::hasMediator(const CuiMediator &mediator) const
{
    return m_mediators.find(const_cast<CuiMediator *>(&mediator)) != m_mediators.end();
}

CuiMediator *CuiWorkspace::findMediatorByType(const std::type_info &type)
{
    for (std::set<CuiMediator *>::const_iterator it = m_mediators.begin(); it != m_mediators.end(); ++it)
        if (typeid(**it) == type)
            return *it;
    return nullptr;
}

CuiMediator *CuiWorkspace::findMediatorByPage(const UIPage &page)
{
    for (std::set<CuiMediator *>::const_iterator it = m_mediators.begin(); it != m_mediators.end(); ++it)
        if (&(*it)->getPage() == &page)
            return *it;
    return nullptr;
}

CuiMediator *CuiWorkspace::focusTopMediator(const CuiMediator *ignoreMediator)
{
    const UIBaseObject::UIObjectList &children = m_page.GetChildrenRef();
    for (UIBaseObject::UIObjectList::const_iterator it = children.begin(); it != children.end(); ++it)
    {
        UIBaseObject *const object = *it;
        if (object && object->IsA(TUIPage))
        {
            CuiMediator *const mediator = findMediatorByPage(*static_cast<UIPage *>(object));
            if (mediator && mediator != ignoreMediator && mediator->isActive())
            {
                focusMediator(*mediator, true);
                return mediator;
            }
        }
    }
    return nullptr;
}

void CuiWorkspace::positionMediator(CuiMediator &mediator, const UIPoint &pt, bool squash)
{
    UIPage &page = mediator.getPage();
    const UIRect target(pt.x, pt.y, pt.x + page.GetSize().x, pt.y + page.GetSize().y);
    autoPositionMovingRect(&page, target, squash);
}

void CuiWorkspace::positionMediator(CuiMediator &mediator)
{
    positionMediator(mediator, UIManager::gUIManager().GetMouseLocation(), false);
}

void CuiWorkspace::updateOpacities(float opacityEnabled, float opacityDisabled)
{
    for (std::set<CuiMediator *>::const_iterator it = m_mediators.begin(); it != m_mediators.end(); ++it)
    {
        UIPage &page = (*it)->getPage();
        page.SetOpacity(page.IsEnabled() ? opacityEnabled : opacityDisabled);
    }
    m_defaultOpacityEnabled = opacityEnabled;
    m_defaultOpacityDisabled = opacityDisabled;

    if (m_opacityEffectorEnabled)
    {
        if (hooks().setEffectorOpacity)
            hooks().setEffectorOpacity(*m_opacityEffectorEnabled, m_defaultOpacityEnabled);
        else
            setOpacityEffectorTarget(*m_opacityEffectorEnabled, m_defaultOpacityEnabled);
    }
    if (m_opacityEffectorDisabled)
    {
        if (hooks().setEffectorOpacity)
            hooks().setEffectorOpacity(*m_opacityEffectorDisabled, m_defaultOpacityDisabled);
        else
            setOpacityEffectorTarget(*m_opacityEffectorDisabled, m_defaultOpacityDisabled);
    }
}

void CuiWorkspace::setEffectors(UIBaseObject *enableEffector, UIBaseObject *disableEffector)
{
    if (enableEffector)
        enableEffector->Attach(nullptr);
    if (disableEffector)
        disableEffector->Attach(nullptr);
    if (m_opacityEffectorEnabled)
        m_opacityEffectorEnabled->Detach(nullptr);
    if (m_opacityEffectorDisabled)
        m_opacityEffectorDisabled->Detach(nullptr);
    m_opacityEffectorDisabled = disableEffector;
    m_opacityEffectorEnabled = enableEffector;
    if (enableEffector)
    {
        if (hooks().setEffectorOpacity)
            hooks().setEffectorOpacity(*enableEffector, m_defaultOpacityEnabled);
        else
            setOpacityEffectorTarget(*enableEffector, m_defaultOpacityEnabled);
    }
    if (m_opacityEffectorDisabled)
    {
        if (hooks().setEffectorOpacity)
            hooks().setEffectorOpacity(*m_opacityEffectorDisabled, m_defaultOpacityDisabled);
        else
            setOpacityEffectorTarget(*m_opacityEffectorDisabled, m_defaultOpacityDisabled);
    }
}
