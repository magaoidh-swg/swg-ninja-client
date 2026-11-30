// UIManager.h -- the UI singleton: root page, typed object lookup, packing preset manager, canvas registry and the render entry point. SUBSET of the
// original class.
#ifndef SWG_CLIENT_UI_UIMANAGER_H
#define SWG_CLIENT_UI_UIMANAGER_H

#include "UIBaseObject.h"
#include "UINotification.h"
#include "UIPacking.h"

#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

class UICanvas;
struct UIMessage;
struct UIMessageModifierData;
class UIClock;
class UILocalizedStringFactory;
class UICursor;
class UIActionListener;
class UIIMEManager;
class UISoundCanvas;
class UIPage;
class UIWidget;
class UIEffector;

// Creates the engine canvas for a texture resource (CuiLayer::TextureCanvasFactory, vtable: one virtual). The arguments are the
// namespace and the resource name of a "namespace:name" canvas reference.
class UICanvasFactory
{
public:
    virtual UICanvas *createCanvas(const UINarrowString &canvasNamespace, const UINarrowString &name) = 0;
protected:
    ~UICanvasFactory() {}
};

// Turns "@table:key" references into text (CuiLayer::StringFactory, vtable: one virtual; UILocalizedStringFactory is the base class
// the UIManager keeps in a list at +0x6c).
class UILocalizedStringFactory
{
public:
    virtual bool GetLocalizedString(const UIString &key, UIString &out) = 0;
    virtual ~UILocalizedStringFactory() {}
};

// Draws the mouse cursor and anything attached to it (CuiLayer::CursorInterface; UIManager::Render calls vtable slot 1).
class UICursorInterface
{
public:
    virtual ~UICursorInterface() {}
    virtual void render(UITime time, UICursor *cursor, UICanvas &canvas, const UIPoint &mouse) = 0;
};

class UIManager : public UINotification
{
public:
    static UIManager &gUIManager();
    static void ExplicitDestroy();
    static bool isUIReady() { return s_ready; }

    // UIManager::SetScriptEngine / ExecuteScript: the
    // original manager starts without an engine; CuiManager installs one.
    void SetScriptEngineEnabled(bool enabled) { mScriptEngineEnabled = enabled; }
    bool HasScriptEngine() const { return mScriptEngineEnabled; }
    void ExecuteScript(const UIString &script, UIBaseObject *context);

    void SetRootPage(UIPage *);                         // also resets the time base and pushes the default palette into the tree
    UIPage *GetRootPage() { return mRootPage; }
    const UIPage *GetRootPage() const { return mRootPage; }
    UIBaseObject *GetObjectFromPath(const char *path) const;
    UIBaseObject *GetObjectFromPath(const char *path, UITypeID type) const;
    const UIPacking::Manager &GetPackingManager() const { return *mPackingManager; }

    // --- canvases -----------------------------------------------------------------------------------------------------------
    // "namespace:name" (or just "name") -> the registered canvas; an unknown name is asked of the first canvas factory and the answer (even a null
    // one) is remembered under that name. The created canvas is named "namespace:name" ("name" when the namespace is empty).
    UICanvas *GetCanvas(const UIString &name);
    UICanvas *GetCanvas(const UIString &canvasNamespace, const UIString &name);
    void GetCanvases(std::vector<UICanvas *> &out) const;                               // every created (non-null) canvas
    // every registered canvas named `canvasName` (in any namespace) reloads the texture "texture/" + textureName + ".dds" (the prefix
    // suffix are added only when missing) through UICanvas::Reload (slot 48)
    void SetCursorSet(const UINarrowString &canvasName, const UINarrowString &textureName);
    void AddCanvasFactory(UICanvasFactory *factory);
    void RemoveCanvasFactory(UICanvasFactory *factory);
    void SetCursorInterface(UICursorInterface *cursorInterface) { mCursorInterface = cursorInterface; }
    UICursorInterface *GetCursorInterface() const { return mCursorInterface; }

    // --- locale -------------------------------------------------------------------------------------------------------------
    // the locale string the exe stores at +0xf0 (CuiManager::install copies the shared locale pointer there): "en", "ja", ...; text wrapping
    // switches to the Japanese line break rules for "ja"
    const UINarrowString &GetLocale() const { return mLocale; }
    void SetLocale(const UINarrowString &locale) { mLocale = locale; }

    // --- sound / actions (the hooks the control widgets use) ---------------------------------------------------------------------
    void SetSoundCanvas(UISoundCanvas *canvas) { mSoundCanvas = canvas; }            // the pointer at +8
    UISoundCanvas *GetSoundCanvas() const { return mSoundCanvas; }
    void PlaySound(const char *fileName) const;                                      // nothing without a sound canvas
    void PlaySoundGenericNegative() const;
    void SetActionListener(UIActionListener *listener) { mActionListener = listener; }   // the pointer at +0xe0
    bool NotifyActionListener(const UIBaseObject &object) const;                     // false without a listener

    // --- input method editor (the text boxes ask it for the composition string) ------------------------------------------------
    UIIMEManager &getUIIMEManager();                                                 // a null manager until one is installed
    void SetIMEManager(UIIMEManager *manager) { mIMEManager = manager; }

    // --- localization ------------------------------------------------------------------------------------------------------------
    // A string that starts with '@' is a reference: the registered factories are asked in order; when none knows it the result is "[<reference>]" and
    // false is returned. Any other string is returned unchanged.
    bool LocalizeString(const UIString &source, UIString &out) const;
    void AddStringFactory(UILocalizedStringFactory *factory);
    void RemoveStringFactory(UILocalizedStringFactory *factory);

    // --- animation / render --------------------------------------------------------------------------------------------------
    UITime GetAnimationState() const;
    void AddClock(UIClock *clock);
    void RemoveClock(UIClock *clock);
    void Update(UITime ticks);                                                          // advances the registered clocks by `ticks`
    // With a root page: the milliseconds since the time base become 1/60 s ticks, _ftol(floor(elapsed * 0.06f)); below one tick nothing else
    // happens; otherwise the clocks advance (their notification steps the effectors, Notify), the time base moves on by _ftol(ticks * 16.666666f) ms only, so
    // the fraction of a tick carries over, and the context requests count down and fire, else the widget under the mouse decides the tooltip countdown
    // and the hover press of an auto-press button a drag rests on.  Then (also without a root page) a dragged object's target is worked out again and the
    // heartbeat notification goes out.  Returns the ticks applied.
    UITime Update();
    // New code, no counterpart in the original (src/shared/foundation/HighFrameRate.h): above the original's 30 frames a second the UI keeps the original's
    // rhythm.  With a pacing set, Update() asks begin() first and does nothing (returns 0, as a frame that reached no tick) unless it answers true -- a frame of
    // the original's 30 frames a second pacing is owed a UI update -- and calls end(the ticks applied) after it.  Every effector step, per-frame listener and
    // countdown then runs as often a second as in the original.  nullptr (the default, and [ClientImprovements] enabled=0) is the original's behaviour: every frame.
    struct UpdatePacing
    {
        bool (*begin)();
        void (*end)(UITime ticksApplied);
    };
    static void SetUpdatePacing(const UpdatePacing *pacing);
    static const UpdatePacing *GetUpdatePacing();
    void ResetTime();                                                                   // time base := now (SetRootPage calls it)
    // the millisecond clock of Update and ResetTime (the original calls timeGetTime through UISystemDependancies). Default: std::chrono.
    static void SetTimeSource(std::function<unsigned long()> source);
    void Render(UICanvas &canvas);
    // DrawCursor: on, the hover state of the page tree is refreshed again (+0x5d); off, the control a button went down on is let go
    void SetDrawCursor(bool b);
    bool GetDrawCursor() const { return mDrawCursor; }
    void SetMouseLocation(const UIPoint &p) { mLastMouseCoord = p; }
    const UIPoint &GetMouseLocation() const { return mLastMouseCoord; }

    // --- input -------------------------------------------------------------------------------------------------------
    // the application hands every input message here; the root page gets it after the manager's bookkeeping (see UIManager.cpp for the
    // one part that is not implemented)
    bool ProcessMessage(const UIMessage &msg);
    bool IsContextMessage(const UIMessage &msg, bool primary) const;
    // the alternate context request (primary false) takes `msg` as the message that starts it and `holdTime` (1/60 s ticks) as the delay; the
    // primary one is not changed (the original does nothing for primary true)
    void SetContextMessage(const UIMessage &msg, long holdTime, bool primary);
    UIWidget *GetFocusedLeafWidget();                                                    // the root page's focused leaf
    UIWidget *GetMouseDownControl() const { return mMouseDownControl; }                  // +0x38
    const UIPoint &GetLastMouseCoord() const { return mLastMouseCoord; }                 // +0x28
    float GetDragThreshold() const { return mDragThreshold; }                            // +0x48 (5.0)
    void ClearMouseDownControl();
    void SendMouseMove();                                                                // a MouseMove at the last position, processed even though it did not move

    // --- drag and drop ----------------------------------------------------------------------------------------------------
    // A drag starts when the mouse moves farther than the drag threshold from where the drag button went down on a Dragable widget: the first dragable
    // widget of the parent chain gives its drag object through UIWidget::GetCustomDragWidget (the widget itself without a CustomDragWidget)
    // the source and its parent widget get DragStart, the counter (+0xd4) goes up and the object follows the pointer (drawn half transparent by Render).  Every move
    // looks for the target (GetDragTarget) and sends it DragOver; the drag button's release sends DragEnd (the target accepts) or DragCancel to the source, its parent
    // and the target; Escape aborts it (DragCancel).
    void SetDragButton(int buttonNumber);                                               // 0 left, 1 right, 2 middle, else none (message type 0x24)
    // holds `source` and `echo` (both null ends the drag), clamps `offset` into [-echo size, 0] and stores it, releases the previous pair, clears drag good
    void SetDragEcho(UIWidget *source, UIWidget *echo, const UIPoint &offset);
    void ShowDragEcho(bool show) { mShowDragEcho = show; }
    const UIPoint &getDragEchoOffset() const { return mDragEchoOffset; }
    // the widget under `point` (or the first parent reached through DropToParent) whose DragAccepts lists the DragType of the dragged object; `dragOk`
    // is that widget's IsDropOk for the object.  Null (and dragOk false) without a DragType, or when no widget accepts it.
    UIWidget *GetDragTarget(const UIPoint &point, bool &dragOk);
    // DragCancel to `dragTarget` (unless it is the source), the source and the source's parent widget, then the drag ends
    void AbortDragAndDrop(UIWidget *dragTarget);
    UIWidget *GetDragObject() const { return mDragObject; }                             // +0x3c
    UIWidget *GetDragSource() const { return mDragSource; }                             // +0x40
    bool IsDragGood() const { return mDragAcceptable; }                                 // +0x55
    bool IsAttemptingToDrag() const { return mDragAllowed; }                            // +0x56
    bool GetShowDragEcho() const { return mShowDragEcho; }                              // +0x54
    int GetDragCounter() const { return mDragCounter; }                                 // +0xd4 (SwgCuiToolbar reads it)
    int GetDragStartMessageType() const { return mDragStartMessageType; }               // *(+0xc8)
    int GetDragEndMessageType() const { return mDragEndMessageType; }                   // *(+0xcc)

    // context requests (the two ContextInfo blocks at +0x88 / +0xa8)
    // A press of the context button (primary: right button, released at once on RightMouseUp; alternate: left button held for `delay` ticks) arms a request; when it
    // runs out (Update) the first context capable widget under the request point gets a ContextRequest message (Data = requestData).
    struct ContextInfo
    {
        ContextInfo();
        bool update(long ticks);
        void checkDragActivate(const UIManager &manager, const UIPoint &point);
        bool checkRequest(bool start, const UIMessage &msg);
        void reset() { pending = false; }
        int messageType;                                                                // *(+0): the message that starts the request
        int messageCompleteType;                                                        // *(+4): the message that fires it at once (-1: none, the original's null)
        long delay;                                                                     // +8 (15)
        long countdown;                                                                 // +0xc
        bool pending;                                                                   // +0x10
        UIPoint requestPoint;                                                           // +0x14
        short requestData;                                                              // +0x1c (0 primary, 1 alternate)
    };
    const ContextInfo &GetContextInfo(bool primary) const { return primary ? mContextInfo : mContextInfoAlternate; }

    // --- hover ------------------------------------------------------------------------------------------------------------
    void ResetTooltipCountdown() { mTooltipCountdown = mTooltipDelay; }
    void ResetHoverPressCountdown() { mHoverPressCountdown = mHoverPressTicks; mHoverPressComplete = false; }
    void SetLastWidgetUnderMouse(UIWidget *widget);
    int GetHoverPressCountdown() const { return mHoverPressCountdown; }                 // +0x18
    bool GetHoverPressComplete() const { return mHoverPressComplete; }                  // +0x20
    bool GetUpdateUnderMouse() const { return mUpdateUnderMouse; }                      // +0x5d
    unsigned long GetCurrentTick() const { return mCurrentTick; }                       // +0xdc
    // +0x80: Update ends every heartbeat with an ObjectChanged notification to its listeners
    UINotificationServer &GetHeartbeatNotificationServer() { return *mHeartbeatNotificationServer; }

    // The context widget stack (+0xd8 the context page, +0xe9 the keystroke-pops flag, PopContextWidgets) lives in the uiMenu
    // library (UIMenuContext), which links against this one: it installs these so that ProcessMessage routes input through the open popup
    // radial menu and pops it when the popup does not take a message
    struct ContextStack
    {
        UIPage *(*getContextPage)();                 // UIManager +0xd8
        void (*popContextWidgets)(UIWidget *upTo);
        bool (*getKeystrokePopsContext)();           // +0xe9
        void (*setKeystrokePopsContext)(bool b);
        void (*updatePendingPops)();                 // the tail of Notify (the widgets queued by PopContextWidgetsNextFrame)
    };
    static void SetContextStack(const ContextStack &stack);

    // The tooltip.  +0x10 counts the 1/60 s ticks down while the pointer rests on one widget (+0x44) and no button is held; at zero the
    // DrawCursor path of Render draws the tooltip of the widget under the pointer next to the cursor.  +0x14 is the delay (40 ticks, CuiPreferences
    // "tooltipDelaySecs").  The tooltip styles (UITooltipStyle) and the per-cell tooltips (UITable) live in libraries that link this one
    // they install these.
    struct TooltipHooks
    {
        // an empty text selects the style-only forms the original calls then (Measure / Render(canvas, time))
        UISize (*measure)(const UIBaseObject &style, const UIString &text);
        void (*render)(const UIBaseObject &style, UICanvas &canvas, const UIString &text, UITime time);
        bool (*localTooltipAt)(const UIWidget &widget, const UIPoint &point, UIString &text);               // UIWidget::GetLocalTooltipAt as UITable overrides it
    };
    static void SetTooltipHooks(const TooltipHooks &hooks);
    void SetTooltipDelay(float seconds) { mTooltipDelay = static_cast<int>(seconds * 60.0f); }
    int GetTooltipDelay() const { return mTooltipDelay; }
    int GetTooltipCountdown() const { return mTooltipCountdown; }                                          // +0x10
    UIWidget *GetTooltipWidget() const { return mTooltipWidget; }                                          // +0x44 (the manager holds a reference)
    // the text and the style the tooltip of the pointer position would show (the walk of Render), false when there is no tooltip style on the way (a
    // style with an empty text is the style-only tooltip of the original)
    bool GetTooltipAt(const UIPoint &point, UIString &text, const UIBaseObject *&style) const;
    bool IsTooltipShowing() const;                                                                         // the countdown ran out (or the widget wants no delay)
    bool GetContextPopWasMouseUp() const { return mContextPopWasMouseUp; }               // +0xe8

    // --- effectors --------------------------------------------------------------------------------------------------
    // The manager keeps a multimap {UIEffector *, UIBaseObject *} of the running effectors (an STLport red-black tree at +0x70 in the original; both
    // sides hold a reference). It steps them once per UI clock notification (Notify, below), after listening to the clock from the first Update().
    // also for a widget: allowDuplicates true: with allowDuplicates false an effector already running on `context` is left alone
    // otherwise OnCreate runs and, when it answers Continue, the pair is attached and added.
    void ExecuteEffector(UIEffector *effector, UIBaseObject *context, bool allowDuplicates = false);
    bool HasEffector(const UIEffector *effector, const UIBaseObject *context) const;        // a null context matches any object
    // also for a widget: stops `effector` on `context` (a null context: on every object it runs on): OnDestroy, then both released
    void CancelEffector(UIEffector *effector, UIBaseObject *context);
    // stops every effector of type `type` (the original's callers pass TUIEffector 0x42, SwgCuiCombatQueue TUIColorEffector) running on
    // `context`, optionally on all its descendants as well. Does nothing while the list is being walked or the manager is shutting down.
    void CancelEffectorsFor(UIBaseObject *context, bool childObjects = false, UITypeID type = TUIEffector);
    // the UIBaseObject destructor's call: CancelEffectorsFor(object, false, TUIEffector) on the singleton when there is one
    static void CancelEffectorsForDestroyedObject(UIBaseObject *object);
    size_t GetEffectorCount() const { return mEffectors.size(); }
    // UINotification slot 0, the manager listens to the UI clock: steps every running effector against its object; an effector or object
    // nobody else holds any more (reference count below 2) or an Effect() that answers Stop ends the pair. Then the hover state of the page tree is
    // refreshed once per time stamp (UIPage::UpdateUnderMouse) while no button is held, and the deferred context pops run.
    virtual void Notify(UINotificationServer *notifyingObject, UIBaseObject *contextObject, UINotification::Code notificationCode);

    // Bookkeeping for behaviour that is deliberately not implemented: each distinct description is logged once to stderr as
    // "UNIMPLEMENTED: <what>" and kept, so tests and tools can see which paths a given input reached.
    static void reportUnimplemented(const char *what);
    static const std::set<std::string> &unimplementedReports();
    static void clearUnimplementedReports();
    // UIManager::UpdateTooltip: derives the displayed text from a tooltip string. A string that does not start with '@' is used as is; an
    // "@table:key" reference is looked up through the resolver installed with SetStringResolver, else through the registered string factories (LocalizeString) and, when it
    // cannot be resolved, shown as "[@table:key]" exactly as the original does for a missing entry.
    typedef bool (*StringResolver)(const UIString &reference, UIString &text);
    static void SetStringResolver(StringResolver resolver);
    static void UpdateTooltip(const UIString &tooltip, UIString &localTooltip);

private:
    UIManager();
    ~UIManager();
    UITime UpdateClockAndPointer();                                                     // the body of Update, without the update pacing
    UIManager(const UIManager &);
    UIManager &operator=(const UIManager &);

    UIPage *mRootPage;                      // +4
    bool mScriptEngineEnabled;              // logical presence of original +0x0c engine
    UIPoint mLastMouseCoord;                // +28
    unsigned long mLastUpdateTime;          // +58 (ms)
    bool mDrawCursor;                       // +5c
    bool mUpdateUnderMouse;                 // +5d (true): Notify refreshes the hover state of the page tree
    UIPoint mMouseDownPoint;                // +30 (where the button that set mMouseDownControl went down)
    UIWidget *mMouseDownControl;            // +38 (attached)
    UIWidget *mDragObject;                  // +3c (attached: the dragged object, the "drag echo")
    UIWidget *mDragSource;                  // +40 (attached)
    float mDragThreshold;                   // +48 (5.0)
    UIPoint mDragEchoOffset;                // +4c
    bool mShowDragEcho;                     // +54 (true)
    bool mDragAcceptable;                   // +55 (the target under the pointer takes the object: "drag good")
    bool mDragAllowed;                      // +56 (the control the drag button went down on is dragable: "attempt to drag")
    ContextInfo mContextInfo;               // +88 (RightMouseDown, completed by RightMouseUp, request data 0)
    ContextInfo mContextInfoAlternate;      // +a8 (LeftMouseDown held, request data 1)
    int mDragStartMessageType;              // *(+c8): UIMessage::LeftMouseDown (SetDragButton, button 0)
    int mDragEndMessageType;                // *(+cc): UIMessage::LeftMouseUp
    UIMessageModifierData *mDragModifier;   // +d0: the buttons that must be held while the mouse moves for a drag (the left one)
    int mDragCounter;                       // +d4: the drags started so far
    unsigned long mCurrentTick;             // +dc: the time stamp of the last Update (timeGetTime)
    UINotificationServer *mHeartbeatNotificationServer;   // +80
    static bool s_forceMouseMove;
    bool mContextPopWasMouseUp;             // +e8: the last pop of the context stack by ProcessMessage came from a mouse button release
    int mTooltipCountdown;                  // +10
    int mTooltipDelay;                      // +14 (40)
    int mHoverPressCountdown;               // +18
    int mHoverPressTicks;                   // +1c (50)
    bool mHoverPressComplete;               // +20
    UITime mTooltipAnimationState;          // +24: passed to the tooltip style; the original never writes it (0 here)
    UIWidget *mTooltipWidget;               // +44: the widget the pointer rests on, mLastWidgetUnderMouse (attached)
    void RenderTooltip(UICanvas &canvas, UIWidget &start, const UICursor *cursor);
    std::map<UIString, std::map<UIString, UICanvas *> > mCanvases;   // +60
    std::vector<UICanvasFactory *> mCanvasFactories;                 // +64
    std::vector<UIClock *> mClocks;                                  // +68
    UIPacking::Manager *mPackingManager;    // +0x78
    std::multimap<UIEffector *, UIBaseObject *> mEffectors;   // +0x70 (insert-equal tree keyed by the effector pointer)
    bool mInDestructor;                     // +0x74
    bool mClockListening;                   // +0x75 (the manager has registered itself with the UI clock)
    static bool s_effectorListLock;
    UICursorInterface *mCursorInterface;    // +e4
    UISoundCanvas *mSoundCanvas;            // +8
    UIActionListener *mActionListener;      // +e0
    UIIMEManager *mIMEManager;
    UINarrowString mLocale;                 // +f0 (a pointer in the original)
    std::vector<UILocalizedStringFactory *> mStringFactories;   // +6c
    static UIManager *s_singleton;
    static bool s_ready;
};

#endif
