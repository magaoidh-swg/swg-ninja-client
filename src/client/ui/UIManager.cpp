// UIManager.cpp -- see UIManager.h.
#include "UIManager.h"

#include "UIActionListener.h"
#include "UIButton.h"
#include "UICanvas.h"
#include "UIClock.h"
#include "UICursor.h"
#include "UIEffector.h"
#include "UIIMEManager.h"
#include "UIOutputStream.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIScriptEngine.h"
#include "UIPalette.h"
#include "UITextbox.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <mutex>

// the UI library's timer period object (UISystemDependancies.cpp) is part of every program that has a UIManager, as it is part of the original image
// nothing calls into that file, so the linker is asked for its marker symbol (x86 C names carry a leading underscore)
#if defined(_MSC_VER)
#if defined(_M_IX86)
#pragma comment(linker, "/include:_swgUiSystemDependanciesLinked")
#else
#pragma comment(linker, "/include:swgUiSystemDependanciesLinked")
#endif
#endif

UIManager *UIManager::s_singleton = nullptr;
bool UIManager::s_ready = false;
bool UIManager::s_forceMouseMove = false;
bool UIManager::s_effectorListLock = false;

namespace
{
    UIManager::ContextStack s_contextStack = { nullptr, nullptr, nullptr, nullptr, nullptr };

    // UIPoint::Magnitude: x * x + y * y in 32-bit integers (imul, wrapping), fild, fsqrt on the x87 stack; every caller compares the result with a
    // float threshold.  The double square root of the 32-bit integer decides those comparisons the same way (a float sqrt would round first).
    double magnitude(long x, long y)
    {
        const unsigned dx = static_cast<unsigned>(x);
        const unsigned dy = static_cast<unsigned>(y);
        return std::sqrt(static_cast<double>(static_cast<int>(dx * dx + dy * dy)));
    }

    bool isReleaseMessage(int type) { return type == UIMessage::LeftMouseUp || type == UIMessage::MiddleMouseUp || type == UIMessage::RightMouseUp; }
}

void UIManager::SetContextStack(const ContextStack &stack) { s_contextStack = stack; }

// with a script engine the original sets the byte at UIManager +0xf4 around the call (nothing reads it) and drops the error text the engine writes
void UIManager::ExecuteScript(const UIString &script, UIBaseObject *context)
{
    if (mScriptEngineEnabled)
        UIScriptEngine::Execute(script, context);
}

namespace
{
    UIManager::TooltipHooks s_tooltipHooks = { nullptr, nullptr, nullptr };
}

void UIManager::SetTooltipHooks(const TooltipHooks &hooks) { s_tooltipHooks = hooks; }

namespace
{
    std::mutex &managerMutex() { static std::mutex m; return m; }   // stands in for the critical section
    std::set<std::string> &reports() { static std::set<std::string> r; return r; }

    std::function<unsigned long()> &timeSource()
    {
        static std::function<unsigned long()> s = []() -> unsigned long {
            using namespace std::chrono;
            return static_cast<unsigned long>(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
        };
        return s;
    }
}

// the members this reconstruction keeps: the primary context request starts on RightMouseDown and fires at once on RightMouseUp, the alternate one
// starts on LeftMouseDown with request data 1; both wait 15 ticks.  SetDragButton(0): the left button drags.
UIManager::UIManager() : mRootPage(nullptr), mScriptEngineEnabled(false), mLastMouseCoord(0, 0), mLastUpdateTime(0), mDrawCursor(true), mUpdateUnderMouse(true), mMouseDownPoint(0, 0),
      mMouseDownControl(nullptr), mDragObject(nullptr), mDragSource(nullptr), mDragThreshold(5.0f), mDragEchoOffset(0, 0), mShowDragEcho(true), mDragAcceptable(false),
      mDragAllowed(false), mContextInfo(), mContextInfoAlternate(), mDragStartMessageType(UIMessage::LeftMouseDown), mDragEndMessageType(UIMessage::LeftMouseUp),
      mDragModifier(new UIMessageModifierData), mDragCounter(0), mCurrentTick(0), mHeartbeatNotificationServer(new UINotificationServer), mContextPopWasMouseUp(false),
      mTooltipCountdown(0), mTooltipDelay(0x28), mHoverPressCountdown(0), mHoverPressTicks(0x32), mHoverPressComplete(false), mTooltipAnimationState(0), mTooltipWidget(nullptr),
      mPackingManager(new UIPacking::Manager), mInDestructor(false), mClockListening(false), mCursorInterface(nullptr), mSoundCanvas(nullptr), mActionListener(nullptr),
      mIMEManager(nullptr), mLocale("en")
{
    mContextInfo.messageType = UIMessage::RightMouseDown;                          // *(+0x88) = 9
    mContextInfo.messageCompleteType = UIMessage::RightMouseUp;                    // +0x8c = new UIMessage, type 0x10
    mContextInfoAlternate.messageType = UIMessage::LeftMouseDown;                  // *(+0xa8) = 7
    mContextInfoAlternate.requestData = 1;                                         // +0xc4
    SetDragButton(0);
}

// the canvas registry part: every registered canvas is released
UIManager::~UIManager()
{
    // stop listening to the UI clock, then no effector may be cancelled any more while the tree is torn down
    if (UIClock *const clock = UIClock::GetSingleton())
        clock->StopListening(this);
    mInDestructor = true;
    SetRootPage(nullptr);
    SetLastWidgetUnderMouse(nullptr);
    delete mDragModifier;
    mDragModifier = nullptr;
    delete mHeartbeatNotificationServer;
    mHeartbeatNotificationServer = nullptr;
    for (std::map<UIString, std::map<UIString, UICanvas *> >::iterator ns = mCanvases.begin(); ns != mCanvases.end(); ++ns)
        for (std::map<UIString, UICanvas *>::iterator c = ns->second.begin(); c != ns->second.end(); ++c)
            if (c->second)
                c->second->Detach(nullptr);
    mCanvases.clear();
    // the references the running effectors hold on both sides are given back (Detach on the pair of every entry)
    std::multimap<UIEffector *, UIBaseObject *> effectors;
    effectors.swap(mEffectors);
    for (std::multimap<UIEffector *, UIBaseObject *>::iterator i = effectors.begin(); i != effectors.end(); ++i)
    {
        i->first->Detach(nullptr);
        i->second->Detach(nullptr);
    }
    delete mPackingManager;
    mPackingManager = nullptr;
}

UIManager &UIManager::gUIManager()
{
    std::lock_guard<std::mutex> lock(managerMutex());
    if (!s_singleton)
    {
        s_singleton = new UIManager;
        s_ready = true;
    }
    return *s_singleton;
}

void UIManager::ExplicitDestroy()
{
    s_ready = false;
    UIManager *m = nullptr;
    {
        std::lock_guard<std::mutex> lock(managerMutex());
        m = s_singleton;
        s_singleton = nullptr;
    }
    delete m;
}

// the control a button went down on and the drag pair are let go (they belong to the old tree); after the swap the update time base, the tooltip
// countdown and the hover press countdown are reset and, with a new root, the default palette the root names is pushed into
// every object of the tree: Pal* properties set while loading found no palette yet (no root page) and only take effect here.  The last
// widget under the mouse (+0x44) is kept, as in the original; the next Update replaces it.
void UIManager::SetRootPage(UIPage *newRoot)
{
    if (mMouseDownControl)
    {
        mMouseDownControl->Detach(nullptr);
        mMouseDownControl = nullptr;
    }
    if (mDragObject)
    {
        mDragObject->Detach(nullptr);
        mDragObject = nullptr;
    }
    if (mDragSource)
    {
        mDragSource->Detach(nullptr);
        mDragSource = nullptr;
    }
    if (newRoot)
        newRoot->Attach(nullptr);
    if (mRootPage)
        mRootPage->Detach(nullptr);
    mRootPage = newRoot;
    ResetTime();
    ResetTooltipCountdown();
    ResetHoverPressCountdown();
    if (mRootPage)
        if (UIPalette *palette = UIPalette::GetDefaultPalette())
            palette->ApplyToUI();
}

void UIManager::SetDrawCursor(bool b)
{
    mDrawCursor = b;
    if (b)
    {
        mUpdateUnderMouse = true;                                                   // +0x5d
        return;
    }
    if (mMouseDownControl)
    {
        mMouseDownControl->Detach(nullptr);
        mMouseDownControl = nullptr;
    }
}

void UIManager::SetTimeSource(std::function<unsigned long()> source)
{
    if (source)
        timeSource() = source;
}

void UIManager::ResetTime() { mLastUpdateTime = timeSource()(); }

UIBaseObject *UIManager::GetObjectFromPath(const char *path) const
{
    if (!mRootPage)
        return nullptr;
    return mRootPage->GetObjectFromPath(path);
}

UIBaseObject *UIManager::GetObjectFromPath(const char *path, UITypeID type) const
{
    if (!mRootPage)
        return nullptr;
    return mRootPage->GetObjectFromPath(path, type);
}

namespace
{
    UIManager::StringResolver s_stringResolver = nullptr;
}

void UIManager::SetStringResolver(StringResolver resolver) { s_stringResolver = resolver; }

void UIManager::UpdateTooltip(const UIString &tooltip, UIString &localTooltip)
{
    if (tooltip.empty() || tooltip[0] != UIChar('@'))
    {
        localTooltip = tooltip;
        return;
    }
    UIString resolved;
    if (s_stringResolver && s_stringResolver(tooltip, resolved))
    {
        localTooltip = resolved;
        return;
    }
    // one function in the original: the "@" test, then the registered string factories (CuiLayer::StringFactory -> LocalizationManager), then the "[ref]" fallback
    gUIManager().LocalizeString(tooltip, localTooltip);
}

void UIManager::reportUnimplemented(const char *what)
{
    std::set<std::string> &r = reports();
    if (r.insert(what ? what : "").second)
        std::fprintf(stderr, "UNIMPLEMENTED: %s\n", what ? what : "");   // not the ui.log stream: that file stays byte-identical to the original's
}

const std::set<std::string> &UIManager::unimplementedReports() { return reports(); }
void UIManager::clearUnimplementedReports() { reports().clear(); }

bool UIManager::LocalizeString(const UIString &source, UIString &out) const
{
    if (source.empty() || source[0] != u'@')
    {
        out = source;
        return true;
    }
    for (size_t i = 0; i < mStringFactories.size(); ++i)
        if (mStringFactories[i]->GetLocalizedString(source, out))
            return true;
    UIString missing(1, u'[');
    missing += source;
    missing.push_back(u']');
    out = missing;
    return false;
}

void UIManager::AddStringFactory(UILocalizedStringFactory *factory) { mStringFactories.push_back(factory); }

void UIManager::RemoveStringFactory(UILocalizedStringFactory *factory)
{
    for (size_t i = 0; i < mStringFactories.size(); ++i)
        if (mStringFactories[i] == factory)
        {
            mStringFactories.erase(mStringFactories.begin() + static_cast<std::ptrdiff_t>(i));
            return;
        }
}

// ------------------------------------------------------------------------------------------------------------------------------------ canvases

// "namespace:name" or just "name"
UICanvas *UIManager::GetCanvas(const UIString &name)
{
    if (!name.empty())
    {
        const size_t colon = name.find(u':');
        if (colon != UIString::npos)
            return GetCanvas(name.substr(0, colon), name.substr(colon + 1));
    }
    return GetCanvas(UIString(), name);
}

// the registration: a known name answers from the registry; an unknown one is created by the first factory
UICanvas *UIManager::GetCanvas(const UIString &canvasNamespace, const UIString &name)
{
    const std::map<UIString, std::map<UIString, UICanvas *> >::const_iterator space = mCanvases.find(canvasNamespace);
    if (space != mCanvases.end())
    {
        const std::map<UIString, UICanvas *>::const_iterator found = space->second.find(name);
        if (found != space->second.end())
            return found->second;
    }
    if (mCanvasFactories.empty())
        return nullptr;
    UICanvas *canvas = mCanvasFactories.front()->createCanvas(UIUnicode::wideToNarrow(canvasNamespace), UIUnicode::wideToNarrow(name));
    if (canvas)
    {
        canvas->Attach(nullptr);
        UIString fullName(canvasNamespace);
        if (!fullName.empty())
            fullName.push_back(u':');
        fullName += name;
        canvas->SetName(UIUnicode::wideToNarrow(fullName));
    }
    mCanvases[canvasNamespace][name] = canvas;
    return canvas;
}

void UIManager::AddCanvasFactory(UICanvasFactory *factory) { mCanvasFactories.push_back(factory); }

void UIManager::RemoveCanvasFactory(UICanvasFactory *factory)
{
    for (size_t i = 0; i < mCanvasFactories.size(); ++i)
        if (mCanvasFactories[i] == factory)
        {
            mCanvasFactories.erase(mCanvasFactories.begin() + static_cast<std::ptrdiff_t>(i));
            return;
        }
}

// ---------------------------------------------------------------------------------------------------------------------------- animation / render

UITime UIManager::GetAnimationState() const { return UIClock::gUIClock().GetTime(); }

// the original keeps the clocks in an ordered set
void UIManager::AddClock(UIClock *clock)
{
    if (std::find(mClocks.begin(), mClocks.end(), clock) == mClocks.end())
        mClocks.push_back(clock);
}

void UIManager::RemoveClock(UIClock *clock)
{
    mClocks.erase(std::remove(mClocks.begin(), mClocks.end(), clock), mClocks.end());
}

void UIManager::GetCanvases(std::vector<UICanvas *> &out) const
{
    for (std::map<UIString, std::map<UIString, UICanvas *> >::const_iterator n = mCanvases.begin(); n != mCanvases.end(); ++n)
        for (std::map<UIString, UICanvas *>::const_iterator c = n->second.begin(); c != n->second.end(); ++c)
            if (c->second)
                out.push_back(c->second);
}

void UIManager::SetCursorSet(const UINarrowString &canvasName, const UINarrowString &textureName)
{
    UINarrowString path;
    if (textureName.find("texture/") == UINarrowString::npos)
        path += "texture/";
    path += textureName;
    if (textureName.find(".dds") == UINarrowString::npos)
        path += ".dds";
    const UIString name(UIUnicode::narrowToWide(canvasName));
    for (std::map<UIString, std::map<UIString, UICanvas *> >::iterator n = mCanvases.begin(); n != mCanvases.end(); ++n)
    {
        const std::map<UIString, UICanvas *>::iterator c = n->second.find(name);
        if (c != n->second.end() && c->second)
            c->second->Reload(path);                                                    // vtable +0xc0
    }
}

// every registered clock advances by `ticks` (1/60 s); per clock
void UIManager::Update(UITime ticks)
{
    for (size_t i = 0; i < mClocks.size(); ++i)
        mClocks[i]->Advance(ticks);
}

// the clock part. The elapsed milliseconds are loaded as a 64-bit integer with a zero high half (fild qword),
// multiplied by the float 0.06f (the product rounds to single precision under the client's 24-bit x87 precision), floored in double
// and truncated (_ftol). The time base advances by _ftol(ticks * 16.666666f).
UITime UIManager::Update()
{
    if (!mClockListening)
    {
        // the first update registers the manager with the UI clock (clock + 0x1c); its Notify steps the effectors
        UIClock::gUIClock().Listen(this);
        mClockListening = true;
    }
    long ticks = 0;
    if (mRootPage)
    {
        const unsigned long now = timeSource()();
        mCurrentTick = now;                                                         // +0xdc
        const unsigned long elapsed = now - mLastUpdateTime;
        const float scaled = static_cast<float>(static_cast<double>(elapsed) * static_cast<double>(0.06f));
        ticks = static_cast<long>(std::floor(static_cast<double>(scaled)));
        if (ticks < 1)
            return 0;                                                               // nothing else this time (no drag target refresh, no heartbeat)
        Update(static_cast<UITime>(ticks));
        mLastUpdateTime += static_cast<unsigned long>(static_cast<long>(static_cast<float>(ticks) * 16.666666f));
        // the context requests, else the widget under the pointer: the tooltip countdown and the hover press of an auto-press button the drag rests on
        if (mContextInfo.update(ticks))
        {
            mContextInfoAlternate.reset();
            ResetTooltipCountdown();
            ResetHoverPressCountdown();
            mRootPage->ReleaseMouseLock(mContextInfo.requestPoint);
        }
        else if (mContextInfoAlternate.update(ticks))
        {
            ResetTooltipCountdown();
            ResetHoverPressCountdown();
            mRootPage->ReleaseMouseLock(mContextInfo.requestPoint);                 // +0x9c: the PRIMARY request point, as the original
        }
        else
        {
            UIWidget *const control = mRootPage->GetWidgetFromPoint(mLastMouseCoord, true);   // vtable +0xa0
            if (control != mTooltipWidget)
            {
                SetLastWidgetUnderMouse(control);
                ResetTooltipCountdown();
                ResetHoverPressCountdown();
            }
            else
            {
                if (mMouseDownControl)
                    ResetTooltipCountdown();
                else
                {
                    const int left = mTooltipCountdown - static_cast<int>(ticks);
                    mTooltipCountdown = left > 0 ? left : 0;
                }
                if (!mHoverPressComplete && mDragObject)
                {
                    const int left = mHoverPressCountdown - static_cast<int>(ticks);
                    mHoverPressCountdown = left > 0 ? left : 0;
                    if (mHoverPressCountdown == 0 && control && control != mDragObject && control->IsA(TUIButton))
                    {
                        UIButton *const button = static_cast<UIButton *>(control);
                        if (button->IsAutoPressByDrag())                            // +0x120 & 0x4000
                            button->Press();
                        mHoverPressComplete = true;
                    }
                }
            }
        }
    }
    // the target under a dragged object can change under a still pointer (3D views): drag good is worked out again; then the heartbeat
    if (mDragObject && mRootPage)
        GetDragTarget(mLastMouseCoord, mDragAcceptable);
    mHeartbeatNotificationServer->SendNotification(UINotification::ObjectChanged, nullptr, false);
    return static_cast<UITime>(ticks);
}

// the root page is drawn first. With the system cursor mode (DrawCursor off) the cursor interface draws the game cursor on top and that is all.
// Otherwise the dragged object is drawn at the pointer (shifted by the drag echo offset) at half opacity in its own colour, then the cursor of the widget
// under the pointer (a drag takes the good / bad drag cursor of the first widget that has one) and, once the tooltip countdown ran out, the tooltip.
void UIManager::Render(UICanvas &canvas)
{
    if (!mRootPage)
        return;
    mRootPage->Render(canvas);                                                      // vtable +0xd0
    if (!mDrawCursor)
    {
        if (mCursorInterface)
            mCursorInterface->render(0, nullptr, canvas, mLastMouseCoord);          // +0xe4 slot 1
        return;
    }
    // the drag echo
    if (mDragObject && mShowDragEcho)
    {
        canvas.Flush();                                                             // vtable +0xac
        canvas.PushState();
        canvas.Translate(mLastMouseCoord.x + mDragEchoOffset.x, mLastMouseCoord.y + mDragEchoOffset.y);
        canvas.Clip(0, 0, mDragObject->GetWidth(), mDragObject->GetHeight());
        canvas.SetOpacity(0.5f);                                                    // inlined: +0x78 = 0.5, colour alpha +0x77 = 0x7f
        canvas.Translate(-mDragObject->GetScrollLocation().x, -mDragObject->GetScrollLocation().y);
        canvas.SetColor(mDragObject->GetColor());                                   // the r, g, b bytes of +0x28
        mDragObject->Render(canvas);                                                // vtable +0xd0
        canvas.PopState();
    }
    // the cursor of the widget under the mouse: from the captured widget (+0x38) when nothing is dragged, else from the widget
    // under the mouse; the first widget of the parent chain gives its own cursor, a drag takes the drag cursor (good / bad, +0x55) of the first widget that has one
    UIWidget *start = mMouseDownControl;
    if (!start || mDragObject)
        start = mRootPage->GetWidgetFromPoint(mLastMouseCoord, true);           // vtable +0xa0
    UICursor *cursor = nullptr;
    UICursor *widgetCursor = nullptr;
    for (const UIBaseObject *object = start; object && !cursor; object = object->GetParent())
    {
        if (!object->IsA(TUIWidget))
            continue;
        const UIWidget *const widget = static_cast<const UIWidget *>(object);
        if (mDragObject)
        {
            UIBaseObject *const drag = mDragAcceptable ? widget->GetDragGoodCursor() : widget->GetDragBadCursor();   // +0x58 / +0x54
            cursor = (drag && drag->IsA(TUICursor)) ? static_cast<UICursor *>(drag) : nullptr;
        }
        if (!widgetCursor)
        {
            const UITextbox *const textbox = dynamic_cast<const UITextbox *>(widget);  // vtable +0x94 (UITextbox)
            widgetCursor = textbox ? textbox->GetMouseCursor() : widget->GetMouseCursor();
        }
    }
    if (!cursor)
        cursor = widgetCursor;
    if (mCursorInterface)
        mCursorInterface->render(UIClock::gUIClock().GetTime(), cursor, canvas, mLastMouseCoord);
    // the tooltip, once the countdown ran out (or at once for a widget without the tooltip delay, +0x100)
    if (start && (mTooltipCountdown == 0 || !start->GetTooltipDelay()))
        RenderTooltip(canvas, *start, cursor);
}

// the walk.  The deepest widget under the point inside `start` (start's vtable +0xa0 with mustGetInput false) and then its parent chain
// every widget's local tooltip (vtable +0x9c with the point, UITable answers per cell; an empty one is asked of the action listener, slot 2) replaces the text;
// the first widget with a tooltip style (+0x74) ends the walk, and so does the first widget with a text (the style search then goes on from that widget up).
// The point handed to the widgets is relative to `start` and moves by each widget's location on the way up -- the original never converts it down to the
// deepest widget.  Returns false when no tooltip style was found (a style with an empty text is the style-only tooltip).
namespace
{
    bool tooltipWalk(UIWidget &start, const UIPoint &point, UIString &text, const UIBaseObject *&style, UIActionListener *listener,
                     bool (*localTooltipAt)(const UIWidget &, const UIPoint &, UIString &))
    {
        text.clear();                                                                // the static string
        style = nullptr;
        UIPoint local = point - start.GetWorldLocation();
        UIBaseObject *walk = start.GetWidgetFromPoint(local, false);                // vtable +0xa0
        UIBaseObject *found = nullptr;                                              // pfVar8: where the style search goes on
        for (; walk; walk = walk->GetParent())
        {
            if (!walk->IsA(TUIWidget))
                continue;
            UIWidget &widget = *static_cast<UIWidget *>(walk);
            if (!localTooltipAt || !localTooltipAt(widget, local, text))
                text = widget.GetLocalTooltipAt(local);                             // vtable +0x9c (the tooltip callback at +0xfc answers first)
            if (text.empty() && listener)
                listener->constructTooltipForObject(widget, text);                  // +0xe0 slot 2
            if (widget.GetTooltipStyle())
            {
                style = widget.GetTooltipStyle();
                found = walk;
                break;
            }
            if (!text.empty())
            {
                found = walk;
                break;
            }
            local += widget.GetLocation();                                          // +0x2c / +0x30
        }
        if (text.empty() && !style)
            return false;
        // the style search from the widget that ended the walk up the chain
        for (UIBaseObject *o = found; o && !style; o = o->GetParent())
            if (o->IsA(TUIWidget))
                style = static_cast<UIWidget *>(o)->GetTooltipStyle();
        return style != nullptr;
    }
}

bool UIManager::GetTooltipAt(const UIPoint &point, UIString &text, const UIBaseObject *&style) const
{
    text.clear();
    style = nullptr;
    if (!mRootPage)
        return false;
    UIWidget *const start = mRootPage->GetWidgetFromPoint(point, true);
    return start && tooltipWalk(*start, point, text, style, mActionListener, s_tooltipHooks.localTooltipAt);
}

bool UIManager::IsTooltipShowing() const
{
    return mTooltipWidget && (mTooltipCountdown == 0 || !mTooltipWidget->GetTooltipDelay());
}

// the tooltip box goes below and right of the cursor picture (its size minus the hot spot), flipped to the other side of the pointer
// when it would come closer than 16 pixels to the right / bottom edge of the root page, and never left of / above the page.  The style is measured / drawn with
// the text, or without it (the style-only tooltip) when the text is empty; the animation state is +0x24.
void UIManager::RenderTooltip(UICanvas &canvas, UIWidget &start, const UICursor *cursor)
{
    UIString text;
    const UIBaseObject *style = nullptr;
    if (!tooltipWalk(start, mLastMouseCoord, text, style, mActionListener, s_tooltipHooks.localTooltipAt))
        return;
    canvas.Flush();                                                                 // vtable +0xac
    if (!s_tooltipHooks.measure || !s_tooltipHooks.render)
        return;
    const UISize size = s_tooltipHooks.measure(*style, text);
    int offsetX = 0, offsetY = 0;
    if (cursor)
    {
        const UISize cursorSize = cursor->GetSize();
        offsetX = cursorSize.x - cursor->GetHotSpot().x;
        offsetY = cursorSize.y - cursor->GetHotSpot().y;
    }
    int x = mLastMouseCoord.x + offsetX;
    int y = mLastMouseCoord.y + offsetY;
    if (mRootPage->GetSize().x - 16 < x + size.x)
        x -= offsetX + size.x;
    if (x < 1)
        x = 0;
    if (mRootPage->GetSize().y - 16 < y + size.y)
        y -= offsetY + size.y;
    if (y < 1)
        y = 0;
    canvas.Translate(x, y);
    s_tooltipHooks.render(*style, canvas, text, mTooltipAnimationState);
    canvas.Translate(-x, -y);
}

void UIManager::SetLastWidgetUnderMouse(UIWidget *widget)
{
    if (widget)
        widget->Attach(nullptr);
    if (mTooltipWidget)
        mTooltipWidget->Detach(nullptr);
    mTooltipWidget = widget;
}

void UIManager::PlaySound(const char *fileName) const
{
    if (mSoundCanvas)
        mSoundCanvas->Play(fileName);
}

void UIManager::PlaySoundGenericNegative() const
{
    if (mSoundCanvas)
        mSoundCanvas->PlaySoundGenericNegative();
}

bool UIManager::NotifyActionListener(const UIBaseObject &object) const
{
    return mActionListener ? mActionListener->performActionForObject(object) : false;
}

UIIMEManager &UIManager::getUIIMEManager()
{
    static UINullIMEManager nullManager;
    return mIMEManager ? *mIMEManager : nullManager;
}

// effectors

namespace
{
    // the pair's key is the effector pointer: equal_range(effector) is the original's lower / upper bound walk
    typedef std::multimap<UIEffector *, UIBaseObject *> EffectorMap;
}

bool UIManager::HasEffector(const UIEffector *effector, const UIBaseObject *context) const
{
    const std::pair<EffectorMap::const_iterator, EffectorMap::const_iterator> range = mEffectors.equal_range(const_cast<UIEffector *>(effector));
    if (!context)
        return range.first != range.second;
    for (EffectorMap::const_iterator i = range.first; i != range.second; ++i)
        if (i->second == context)
            return true;
    return false;
}

void UIManager::ExecuteEffector(UIEffector *effector, UIBaseObject *context, bool allowDuplicates)
{
    if (!effector || !context)
        return;
    if (!allowDuplicates && HasEffector(effector, context))
        return;
    if (effector->OnCreate(context) != UIEffector::Continue)
        return;
    effector->Attach(nullptr);
    context->Attach(nullptr);
    mEffectors.insert(std::make_pair(effector, context));
}

// the original raises the list lock around the walk; a Detach that frees an object reaches CancelEffectorsFor, which then does nothing. The lock
// is only touched when the effector has entries, and it is cleared, not restored, afterwards: a CancelEffector reached from inside a
// Notify / CancelEffectorsFor walk unlocks the list for the rest of that walk, as in the original.
void UIManager::CancelEffector(UIEffector *effector, UIBaseObject *context)
{
    if (mInDestructor || !effector)
        return;
    const std::pair<EffectorMap::iterator, EffectorMap::iterator> range = mEffectors.equal_range(effector);
    if (range.first == range.second)
        return;
    s_effectorListLock = true;
    // the entries are taken out first: OnDestroy / Detach may run arbitrary code (object destructors) that must not see a half-walked list
    std::vector<EffectorMap::value_type> removed;
    for (EffectorMap::iterator i = range.first; i != range.second;)
    {
        if (!context || i->second == context)
        {
            removed.push_back(*i);
            i = mEffectors.erase(i);
        }
        else
            ++i;
    }
    for (size_t i = 0; i < removed.size(); ++i)
    {
        removed[i].first->OnDestroy(context);
        removed[i].first->Detach(nullptr);
        removed[i].second->Detach(nullptr);
    }
    s_effectorListLock = false;
}

void UIManager::CancelEffectorsFor(UIBaseObject *context, bool childObjects, UITypeID type)
{
    if (mInDestructor || s_effectorListLock || !context)
        return;
    s_effectorListLock = true;
    std::vector<EffectorMap::value_type> removed;
    for (EffectorMap::iterator i = mEffectors.begin(); i != mEffectors.end();)
    {
        if (i->second == context && i->first->IsA(type))
        {
            removed.push_back(*i);
            i = mEffectors.erase(i);
        }
        else
            ++i;
    }
    for (size_t i = 0; i < removed.size(); ++i)
    {
        removed[i].first->OnDestroy(context);
        removed[i].first->Detach(nullptr);
        removed[i].second->Detach(nullptr);
    }
    s_effectorListLock = false;
    if (childObjects)
    {
        UIBaseObject::UIObjectList children;
        context->GetChildren(children);
        for (UIBaseObject::UIObjectList::iterator child = children.begin(); child != children.end(); ++child)
            CancelEffectorsFor(*child, true, TUIEffector);
    }
}

// the UIBaseObject destructor: with no manager there is no effector to cancel. The original builds the manager if it is missing.
void UIManager::CancelEffectorsForDestroyedObject(UIBaseObject *object)
{
    if (s_singleton)
        s_singleton->CancelEffectorsFor(object, false, TUIEffector);
}

// the effector part
void UIManager::Notify(UINotificationServer *, UIBaseObject *, UINotification::Code)
{
    s_effectorListLock = true;
    // a snapshot of the pairs; an entry that an Effect() call cancelled meanwhile is skipped (the original walks the live tree, which has no such entry)
    const std::vector<EffectorMap::value_type> pairs(mEffectors.begin(), mEffectors.end());
    for (size_t n = 0; n < pairs.size(); ++n)
    {
        UIEffector *const effector = pairs[n].first;
        UIBaseObject *const object = pairs[n].second;
        bool present = false;
        const std::pair<EffectorMap::iterator, EffectorMap::iterator> range = mEffectors.equal_range(effector);
        for (EffectorMap::iterator i = range.first; i != range.second; ++i)
            if (i->second == object)
            {
                present = true;
                break;
            }
        if (!present)
            continue;
        if (effector->GetRefCount() < 2 || object->GetRefCount() < 2 || effector->Effect(object) != UIEffector::Continue)
        {
            // find the entry again: Effect() may have changed the tree
            const std::pair<EffectorMap::iterator, EffectorMap::iterator> again = mEffectors.equal_range(effector);
            for (EffectorMap::iterator i = again.first; i != again.second; ++i)
                if (i->second == object)
                {
                    mEffectors.erase(i);
                    effector->Detach(nullptr);
                    object->Detach(nullptr);
                    break;
                }
        }
    }
    s_effectorListLock = false;
    // the hover state of the page tree follows the pointer once per time stamp of Update (+0xdc; the static starts at the first stamp seen)
    // while no button is held; with the cursor not drawn the refresh stops after this one
    static bool s_haveLastUpdateTime = false;                                       // bit 0
    static unsigned long s_lastUpdateTime = 0;
    if (!s_haveLastUpdateTime)
    {
        s_haveLastUpdateTime = true;
        s_lastUpdateTime = mCurrentTick;
    }
    if (mUpdateUnderMouse)
    {
        if (s_lastUpdateTime != mCurrentTick && !mMouseDownControl && mRootPage)    // (the original has no root test: the clock only runs with a root page)
        {
            mRootPage->UpdateUnderMouse(mLastMouseCoord);
            s_lastUpdateTime = mCurrentTick;
        }
        if (!mDrawCursor)
            mUpdateUnderMouse = false;
    }
    // the widgets PopContextWidgetsNextFrame queued are popped now (the context stack lives in the uiMenu library)
    if (s_contextStack.updatePendingPops)
        s_contextStack.updatePendingPops();
}

// input

// the message type that asks for the primary (the right button by default, 0x88) or the alternate (the left button, 0xa8) context menu
bool UIManager::IsContextMessage(const UIMessage &msg, bool primary) const
{
    return static_cast<int>(msg.Type) == (primary ? mContextInfo.messageType : mContextInfoAlternate.messageType);
}

// only the alternate request takes a new message and delay
void UIManager::SetContextMessage(const UIMessage &msg, long holdTime, bool primary)
{
    if (primary)
        return;
    mContextInfoAlternate.messageType = static_cast<int>(msg.Type);                // the whole message is copied over *(+0xa8); only its type is compared
    mContextInfoAlternate.delay = holdTime;                                         // +0xb0
}

UIWidget *UIManager::GetFocusedLeafWidget()
{
    return mRootPage ? mRootPage->GetFocusedLeafWidget() : nullptr;
}

void UIManager::ClearMouseDownControl()
{
    if (mMouseDownControl)
        mMouseDownControl->Detach(nullptr);
    mMouseDownControl = nullptr;
}

// ----------------------------------------------------------------------------------------------------------------- context requests

// message type, no completing message, delay 15 ticks, nothing pending
UIManager::ContextInfo::ContextInfo() : messageType(0), messageCompleteType(-1), delay(0xf), countdown(0), pending(false), requestPoint(0, 0), requestData(0) {}

// a pending request counts down; below zero it fires: the first context capable widget (primary for request data 0) up from the deepest input widget
// at the request point gets a ContextRequest with the point local to it.  True when that widget took it.
bool UIManager::ContextInfo::update(long ticks)
{
    if (!pending)
        return false;
    countdown -= ticks;
    if (countdown >= 0)
        return false;
    pending = false;
    UIPage *const root = UIManager::gUIManager().GetRootPage();
    UIWidget *const widget = root ? root->GetWidgetFromPoint(requestPoint, true) : nullptr;   // vtable +0xa0
    if (!widget)
        return false;
    UIWidget *const capable = widget->FindFirstContextCapableWidget(requestData == 0);
    if (!capable)
        return false;
    UIMessage request;
    request.Data = requestData;
    request.Type = UIMessage::ContextRequest;                                       // 0x16
    request.MouseCoords = requestPoint - capable->GetWorldLocation();
    return capable->ProcessMessage(request);                                        // vtable +0xc4
}

// a mouse move farther than the drag threshold from the request point while a button holds a control either cancels the request (a drag is being
// attempted) or fires it at the next update (the held control has a context capable widget)
void UIManager::ContextInfo::checkDragActivate(const UIManager &manager, const UIPoint &point)
{
    if (!pending)
        return;
    if (!(static_cast<double>(manager.mDragThreshold) < magnitude(point.x - requestPoint.x, point.y - requestPoint.y)) || !manager.mMouseDownControl)
        return;
    if (manager.mDragAllowed)                                                       // +0x56
    {
        pending = false;
        return;
    }
    if (manager.mMouseDownControl->FindFirstContextCapableWidget(requestData == 0))
        countdown = 0;
}

// start (no control is held) arms the request on its message with the full delay; otherwise the completing message (the primary's RightMouseUp)
// arms it to fire at the next update
bool UIManager::ContextInfo::checkRequest(bool start, const UIMessage &msg)
{
    if (start)
    {
        if (static_cast<int>(msg.Type) != messageType)
            return false;
        requestPoint = msg.MouseCoords;
        pending = true;
        countdown = delay;
        return true;
    }
    if (messageCompleteType < 0 || static_cast<int>(msg.Type) != messageCompleteType)
        return false;
    requestPoint = msg.MouseCoords;
    pending = true;
    countdown = 0;
    return true;
}

// drag and drop

// the message that may start a drag (the button going down), the one that drops (the button going up) and the button that must be held while moving
void UIManager::SetDragButton(int buttonNumber)
{
    *mDragModifier = UIMessageModifierData();                                       // the nine modifier bytes cleared
    switch (buttonNumber)
    {
    case 0:
        mDragStartMessageType = UIMessage::LeftMouseDown;                           // 7
        mDragEndMessageType = UIMessage::LeftMouseUp;                               // 0xe
        mDragModifier->LeftMouseDown = true;                                        // byte 6
        break;
    case 1:
        mDragStartMessageType = UIMessage::RightMouseDown;                          // 9
        mDragEndMessageType = UIMessage::RightMouseUp;                              // 0x10
        mDragModifier->RightMouseDown = true;                                       // byte 8
        break;
    case 2:
        mDragStartMessageType = UIMessage::MiddleMouseDown;                         // 8
        mDragEndMessageType = UIMessage::MiddleMouseUp;                             // 0xf
        mDragModifier->MiddleMouseDown = true;                                      // byte 7
        break;
    default:
        mDragStartMessageType = UIMessage::NumMessages;                             // 0x24: no message has it
        mDragEndMessageType = UIMessage::NumMessages;
        break;
    }
}

void UIManager::SetDragEcho(UIWidget *source, UIWidget *echo, const UIPoint &offset)
{
    if (source)
        source->Attach(nullptr);
    if (echo)
    {
        echo->Attach(nullptr);
        mDragEchoOffset = offset;
        if (mDragEchoOffset.x > 0)                                                  // min(x, 0), then max(x, -width)
            mDragEchoOffset.x = 0;
        if (mDragEchoOffset.x < -echo->GetWidth())
            mDragEchoOffset.x = -echo->GetWidth();
        if (mDragEchoOffset.y > 0)
            mDragEchoOffset.y = 0;
        if (mDragEchoOffset.y < -echo->GetHeight())
            mDragEchoOffset.y = -echo->GetHeight();
    }
    if (mDragObject)
        mDragObject->Detach(nullptr);
    if (mDragSource)
        mDragSource->Detach(nullptr);
    mDragObject = echo;
    mDragSource = source;
    mDragAcceptable = false;
}

UIWidget *UIManager::GetDragTarget(const UIPoint &point, bool &dragOk)
{
    dragOk = false;
    if (!mDragObject || !mRootPage)                                                 // (the callers only ask while an object is dragged)
        return nullptr;
    UIString dragType;
    mDragObject->GetProperty(UIWidget::PropertyName::DragType, dragType);          // vtable +0x34
    if (dragType.empty())
        return nullptr;
    UIWidget *target = mRootPage->GetWidgetFromPoint(point, true);                 // vtable +0xa0
    while (target)
    {
        if (target->AcceptsDragType(dragType))
        {
            const UIPoint local = point - target->GetWorldLocation();
            dragOk = target->IsDropOk(*mDragObject, dragType, local);              // vtable +0xd4
            return target;
        }
        if (!target->IsDropToParent())                                              // +0x7c & 0x400
            return nullptr;
        target = target->GetParentWidget();
    }
    return nullptr;
}

void UIManager::AbortDragAndDrop(UIWidget *dragTarget)
{
    UIMessage cancel;
    cancel.Type = UIMessage::DragCancel;                                            // 0x1b
    cancel.DragObject = mDragObject;                                                // +0x20 <- +0x3c
    cancel.DragSource = mDragSource;                                                // +0x1c <- +0x40
    cancel.DragTarget = dragTarget;                                                 // +0x24
    if (dragTarget && dragTarget != mDragSource)
        dragTarget->ProcessMessage(cancel);                                         // vtable +0xc4
    if (mDragSource)
    {
        mDragSource->ProcessMessage(cancel);
        if (UIWidget *const parent = mDragSource->GetParentWidget())
            parent->ProcessMessage(cancel);
    }
    SetDragEcho(nullptr, nullptr, UIPoint(0, 0));
}

// the application's input entry.  The manager's bookkeeping comes first -- the tooltip countdown and the context requests, the open popup (context
// page), the drag and drop (the drag start past the threshold, DragOver on every move, DragEnd / DragCancel on the drag button's release, Escape aborts)
// the control a button went down on -- then the root page gets the message, except while an object is dragged over a target that takes it (only MouseMove and the
// IME messages go on then).
// UNIMPLEMENTED (reported once when reached): the IME candidate list page update (types 0x1f..0x22).
bool UIManager::ProcessMessage(const UIMessage &msg)
{
    if (!mRootPage)
        return false;
    const int type = static_cast<int>(msg.Type);

    // the context widget stack (+0xd8): an open popup / radial menu sees the input first
    UIPage *const context = s_contextStack.getContextPage ? s_contextStack.getContextPage() : nullptr;
    const auto popContext = []()
    {
        if (s_contextStack.popContextWidgets)
            s_contextStack.popContextWidgets(nullptr);
    };

    if (type == UIMessage::MouseMove)
    {
        if (mLastMouseCoord.x == msg.MouseCoords.x && mLastMouseCoord.y == msg.MouseCoords.y && !s_forceMouseMove)
            return false;
        // a move restarts the tooltip delay while it is still counting, or when the shown tooltip's pointer went farther than twice the drag threshold
        const float twice = mDragThreshold + mDragThreshold;
        if ((mTooltipCountdown != 0 || static_cast<double>(twice) < magnitude(mLastMouseCoord.x - msg.MouseCoords.x, mLastMouseCoord.y - msg.MouseCoords.y)) &&
            !s_forceMouseMove)
            ResetTooltipCountdown();
        mContextInfo.checkDragActivate(*this, msg.MouseCoords);
        mContextInfoAlternate.checkDragActivate(*this, msg.MouseCoords);
        if (context)
        {
            // the pointer moves over the open popup only (vtable +0xc4 of the context page)
            const bool result = context->ProcessMessage(msg);
            mLastMouseCoord = msg.MouseCoords;
            return result;
        }
        // the drag modifiers (+0xd0): every button of the drag modifier must be held
        const UIMessageModifierData &need = *mDragModifier;
        const UIMessageModifierData &have = msg.Modifiers;
        if ((!need.LeftShift || have.LeftShift) && (!need.RightShift || have.RightShift) && (!need.LeftControl || have.LeftControl) &&
            (!need.RightControl || have.RightControl) && (!need.LeftAlt || have.LeftAlt) && (!need.RightAlt || have.RightAlt) &&
            (!need.LeftMouseDown || have.LeftMouseDown) && (!need.MiddleMouseDown || have.MiddleMouseDown) && (!need.RightMouseDown || have.RightMouseDown))
        {
            if (!mDragObject || !mDragSource)
            {
                if (mMouseDownControl && mDragAllowed &&
                    static_cast<double>(mDragThreshold) < magnitude(msg.MouseCoords.x - mMouseDownPoint.x, msg.MouseCoords.y - mMouseDownPoint.y))
                {
                    UIWidget *const dragged = mMouseDownControl->FindFirstDragableWidget();
                    if (!dragged)
                        mDragAllowed = false;
                    else
                    {
                        UIPoint offset(0, 0);
                        UIWidget *const object = dragged->GetCustomDragWidget(msg.MouseCoords - dragged->GetWorldLocation(), offset);   // vtable +0xd8
                        if (object)
                        {
                            if (UIWidget *const parent = dragged->GetParentWidget())
                            {
                                UIMessage start;
                                start.MouseCoords = msg.MouseCoords - parent->GetWorldLocation();
                                start.Type = UIMessage::DragStart;                      // 0x19
                                start.DragSource = dragged;
                                start.DragObject = object;
                                ++mDragCounter;                                         // +0xd4
                                // the widget being dragged hears it first, then its parent
                                dragged->ProcessMessage(start);
                                parent->ProcessMessage(start);
                                mRootPage->ReleaseMouseLock(msg.MouseCoords);
                            }
                            SetDragEcho(dragged, object, offset);
                        }
                        mMouseDownControl->Detach(nullptr);
                        mMouseDownControl = nullptr;
                    }
                }
            }
            else
            {
                UIWidget *const target = GetDragTarget(msg.MouseCoords, mDragAcceptable);
                if (target)
                {
                    UIMessage over;
                    over.Type = UIMessage::DragOver;                                    // 0x1c
                    over.DragSource = mDragSource;
                    over.DragObject = mDragObject;
                    target->ProcessMessage(over);
                }
            }
        }
        mLastMouseCoord = msg.MouseCoords;
    }
    else if (type < UIMessage::MouseFirst || type > UIMessage::MouseLast)
    {
        if (type == UIMessage::KeyDown || type == UIMessage::KeyRepeat)
        {
            mContextInfo.reset();
            mContextInfoAlternate.reset();
            if (context)
            {
                // Escape closes the popups; any other key goes to the root page with the keystroke-pops flag (+0xe9) raised - a popup that takes the
                // key clears it (UIRadialMenu / UIPopupMenu call SetKeystrokePopsContext(false)); a key nobody handled while the flag is still up closes them
                if (msg.Keystroke == UIMessage::Escape)
                {
                    popContext();
                    return true;
                }
                if (s_contextStack.setKeystrokePopsContext)
                    s_contextStack.setKeystrokePopsContext(true);
                if (mRootPage->ProcessMessage(msg))
                    return true;
                if (s_contextStack.getKeystrokePopsContext && s_contextStack.getKeystrokePopsContext())
                {
                    popContext();
                    return true;
                }
                return false;
            }
            if (msg.Keystroke != UIMessage::Escape)
                return mRootPage->ProcessMessage(msg);
            bool stop = false;
            if (mDragObject || mDragSource)
            {
                UIWidget *const target = GetDragTarget(msg.MouseCoords, mDragAcceptable);
                AbortDragAndDrop(target);
                stop = true;
            }
            if (mMouseDownControl)
            {
                // the exit message makes the root page let go of its mouse locked widget
                UIMessage leave;
                leave.Type = UIMessage::MouseExit;
                leave.MouseCoords = mLastMouseCoord;
                mRootPage->ProcessMessage(leave);
                mMouseDownControl->Detach(nullptr);
                mMouseDownControl = nullptr;
            }
            else if (!stop)
                return mRootPage->ProcessMessage(msg);
            // an enter / exit series gets the hover states right again
            UIMessage move;
            move.Type = UIMessage::MouseMove;
            move.MouseCoords = mLastMouseCoord;
            mRootPage->ProcessMessage(move);
            return true;
        }
        if (type == UIMessage::Character && context)
        {
            // a character nobody takes closes the popups; it is reported as handled either way
            if (!mRootPage->ProcessMessage(msg))
                popContext();
            return true;
        }
    }
    else
    {
        // the mouse buttons and the other mouse messages
        mContextInfo.reset();
        mContextInfoAlternate.reset();
        bool processed = false;
        bool popped = false;
        if (context)
        {
            // the open popup gets the message first.  A message it does not take closes every popup (a click outside the menu, or the release over a popup button
            // that pressed it - UIButton::HandleButtonRelease answers false for popup buttons); every message but a button release is then eaten
            if (!context->ProcessMessage(msg) && s_contextStack.getContextPage && s_contextStack.getContextPage())
            {
                mContextPopWasMouseUp = isReleaseMessage(type);                         // +0xe8
                popped = true;
                popContext();
                mContextInfo.reset();
                mContextInfoAlternate.reset();
            }
            if (!isReleaseMessage(type))
                processed = true;
        }
        if (!popped)
        {
            if (!mContextInfo.checkRequest(mMouseDownControl == nullptr, msg))
                mContextInfoAlternate.checkRequest(mMouseDownControl == nullptr, msg);
        }
        if (type == UIMessage::LeftMouseDown || type == UIMessage::MiddleMouseDown || type == UIMessage::RightMouseDown)
        {
            UIWidget *const hit = mRootPage->GetWidgetFromPoint(msg.MouseCoords, true);        // vtable +0xa0
            if (hit)
                hit->Attach(nullptr);
            if (mMouseDownControl)
                mMouseDownControl->Detach(nullptr);
            mMouseDownControl = hit;
            mMouseDownPoint = msg.MouseCoords;
        }
        else if (mMouseDownControl && isReleaseMessage(type))
        {
            mMouseDownControl->Detach(nullptr);
            mMouseDownControl = nullptr;
        }
        if (type == mDragEndMessageType)
        {
            // the drop: the source, its parent widget and the target (when it is not the source) hear DragEnd when the target takes the object, else DragCancel
            if (mDragObject && mDragSource)
            {
                UIWidget *const target = GetDragTarget(msg.MouseCoords, mDragAcceptable);
                UIMessage drop;
                drop.Type = mDragAcceptable ? UIMessage::DragEnd : UIMessage::DragCancel;   // 0x1b - (+0x55 != 0)
                drop.DragObject = mDragObject;
                drop.DragSource = mDragSource;
                drop.DragTarget = target;
                mDragSource->ProcessMessage(drop);
                if (UIWidget *const parent = mDragSource->GetParentWidget())
                    parent->ProcessMessage(drop);
                if (target && target != mDragSource)
                    target->ProcessMessage(drop);
                SetDragEcho(nullptr, nullptr, UIPoint(0, 0));
                processed = true;
            }
        }
        else if (type == mDragStartMessageType)
            mDragAllowed = mMouseDownControl && mMouseDownControl->IsDragable();       // (+0x7c >> 6) & 1
        // a request whose control has no context capable widget is dropped unless it is about to fire
        if ((!mMouseDownControl || !mMouseDownControl->FindFirstContextCapableWidget(true)) && (!mContextInfo.pending || mContextInfo.countdown > 0))
            mContextInfo.reset();
        if ((!mMouseDownControl || !mMouseDownControl->FindFirstContextCapableWidget(false)) &&
            (!mContextInfoAlternate.pending || mContextInfoAlternate.countdown > 0))
            mContextInfoAlternate.reset();
        if (processed)
            return true;
    }
    if (type > UIMessage::IMEFirst && type < UIMessage::IMELast)
    {
        if (type == UIMessage::IMEChangeCandidate)
            reportUnimplemented("UIManager::ProcessMessage: the IME candidate list page update (Debug.CandidateInfo / CandidateListbox)");
        return mRootPage->ProcessMessage(msg);
    }
    if (!mDragObject || !mDragAcceptable || type == UIMessage::MouseMove)
    {
        const bool handled = mRootPage->ProcessMessage(msg);
        // diagnostic (not in the original): the first 300 left clicks log the widget under the cursor and whether the page tree used the click, so
        // a list selection that fails shows which widget receives the click
        static int s_clickDiagnostics = 0;
        if (type == UIMessage::LeftMouseDown && s_clickDiagnostics < 300)
        {
            ++s_clickDiagnostics;
            const UIWidget *const hit = mRootPage->GetWidgetFromPoint(msg.MouseCoords, true);
            std::fprintf(stderr, "[uidiag] click (%ld,%ld) -> %s [%s] handled=%d\n", static_cast<long>(msg.MouseCoords.x), static_cast<long>(msg.MouseCoords.y),
                         hit ? hit->GetFullPath().c_str() : "(none)", hit ? hit->GetTypeName() : "", handled ? 1 : 0);
        }
        return handled;
    }
    return false;
}

void UIManager::SendMouseMove()
{
    UIMessage move;
    move.Type = UIMessage::MouseMove;
    move.MouseCoords = mLastMouseCoord;
    s_forceMouseMove = true;
    ProcessMessage(move);
    s_forceMouseMove = false;
}
