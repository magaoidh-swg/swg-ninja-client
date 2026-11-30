// UIWidget.h -- base class of every visible UI object: geometry, attribute flags, colours, tooltips, packing info, property set/get.
//
// Recovered object layout (offsets from `this`, UIBaseObject occupies 0x00-0x1b):
//   +1c float mOpacity (1.0)   +20 float mOpacityRelativeMin (0)   +24 float mTextOpacityRelativeMin (0)   +28 UIColor mColor (255,255,255,255)
//   +2c UIPoint mLocation   +34 UISize mSize   +3c UIPoint mScrollLocation   +44 UISize mScrollExtent   +4c float mRotation
//   +50 mCursor  +54 mDragBadCursor  +58 mDragGoodCursor   +5c UIString mTooltip   +68 UIString mLocalTooltip   +74 mTooltipStyle
//   78 mCallbacks*  +7c uint mAttributeBits  +80/+84 SizeInfo* mPackSizes[2]  +88/+8c LocationInfo* mPackLocations[2]
//   +90 UIColor mBackgroundColor (0,0,0,0)   +94 UIColor mBackgroundTint (255,255,255,0)   +98 mRectangleStyles*
//   +9c UISize mMinimumSize (0,0)  +a4 UISize mMaximumSize (0x4000,0x4000)  +ac UISize mMinimumScrollExtent  +b4 UISize mSizeIncrement (1,1)
//   +bc int mCurrentUserModificationType (10 = none)  +c0 UIPoint mUserModificationStartPoint  +c8 UIRect mUserModificationStartWidgetRect
//   +d8 mCursorSet  +dc mBoundaries  +e0 mCustomDragWidget  +e4 mPopupStyle  +e8 UISize mScrollSizePage (0,0)  +f0 UISize mScrollSizeLine (1,1)
//   +f8 mDeformer  +fc mTooltipCallback  +100 bool mTooltipDelay (true)       sizeof == 0x104
// Every reference to another UI class (cursors, tooltip/popup styles, boundaries, deformers, rectangle styles) is held as an opaque
// UIBaseObject reference and only resolved when the referenced class exists (path lookup with the original's UITypeID filter), exactly as
// the original does; until then the raw property string stays in the base property map and is retried by Link().
//
// UNIMPLEMENTED (logged when reached): ProcessMessage / user move+resize dragging, rendering (Render, RenderText, FillHorizontallyAndCap...),
// effector execution (ExecuteEffector/CancelEffector), script execution (OnXxx scripts, RunScript), deformers.  The boundaries (UIBoundary,
// UIBoundaryPolygon, UIWidgetBoundaries) are implemented, and so are
// the drag and drop virtuals IsDropOk [53] / GetCustomDragWidget [54] and AcceptsDragType (with its list parser).
#ifndef SWG_CLIENT_UI_UIWIDGET_H
#define SWG_CLIENT_UI_UIWIDGET_H

#include "UIBaseObject.h"
#include "UIEventCallback.h"
#include "UIPacking.h"

#include <vector>

class UICanvas;
class UICursor;
class UIStyle;
class UIDeformer;
class UIRectangleStyle;
class UIEffector;
class UIWidgetRectangleStyles;
class UIBoundary;
class UIWidgetBoundaries;
struct UIMessage;

class UIWidget : public UIBaseObject
{
public:
    typedef std::vector<UIWidget *> UIWidgetVector;

    enum AttributeBitFlags
    {
        BF_Visible = 0x0000001,
        BF_ForceVisible = 0x0000002,
        BF_Enabled = 0x0000004,
        BF_Selected = 0x0000008,
        BF_UnderMouse = 0x0000010,
        BF_ScrollExtentSet = 0x0000020,
        BF_Dragable = 0x0000040,
        BF_Transient = 0x0000080,
        BF_GetsInput = 0x0000100,
        BF_Activated = 0x0000200,
        BF_DropToParent = 0x0000400,
        BF_ContextToParent = 0x0000800,
        BF_DropFlagOk = 0x0001000,
        BF_UserMovable = 0x0002000,
        BF_UserResizable = 0x0004000,
        BF_UserDragScrollable = 0x0008000,
        BF_ContextCapable = 0x0010000,
        BF_AbsorbsInput = 0x0020000,
        BF_UnderMouseUpdated = 0x0040000,
        BF_Selectable = 0x0080000,
        BF_ContextCapableAlternate = 0x0100000,
        BF_TextOpacityRelativeApply = 0x0200000,
        BF_BackgroundScrolls = 0x0400000,
        BF_TabRoot = 0x0800000,
        BF_AbsorbsTab = 0x1000000,
        BF_UserModifying = 0x2000000
    };

    enum VisualState { Normal = 0, Selected, Disabled, LastState };

    enum UserModificationType { UMT_N, UMT_NE, UMT_E, UMT_SE, UMT_S, UMT_SW, UMT_W, UMT_NW, UMT_MOVE, UMT_DRAGSCROLL, UMT_NONE };

    struct PropertyName
    {
        static const UILowerString AbsorbsInput, AbsorbsTab, Activated, BackgroundColor, BackgroundColorA, BackgroundColorB, BackgroundColorG,
            BackgroundColorR, BackgroundOpacity, BackgroundScrolls, BackgroundTint, BackgroundTintA, BackgroundTintB, BackgroundTintG,
            BackgroundTintR, Color, ColorB, ColorG, ColorR, ContextCapable, ContextCapableAlternate, ContextToParent, Cursor, CursorSet,
            CustomDragWidget, DragAccepts, DragBadCursor, DragGoodCursor, DragType, Dragable, DropToParent, Enabled, Focus, GetsInput,
            LocalTooltip, Location, LocationX, LocationY, MaximumSize, MaximumSizeX, MaximumSizeY, MinimumScrollExtent, MinimumSize,
            MinimumSizeX, MinimumSizeY, OnActivate, OnActivateEffector, OnDeactivate, OnDeactivateEffector, OnDisable, OnDisableEffector,
            OnEnable, OnEnableEffector, OnHide, OnHideEffector, OnHoverIn, OnHoverInEffector, OnHoverOut, OnHoverOutEffector, OnRunScript,
            OnShow, OnShowEffector, OnSizeChanged, Opacity, OpacityRelativeMin, PackLocation, PackSize, PopupStyle, Rotation, ScrollExtent,
            ScrollLocation, ScrollSizeLine, ScrollSizePage, Selectable, Shear, Size, SizeIncrement, SizeX, SizeY, TabRoot,
            TextOpacityRelativeApply, TextOpacityRelativeMin, Tooltip, TooltipDelay, TooltipStyle, UserDragScrollable, UserMovable,
            UserResizable, Visible;
    };

    struct MethodName
    {
        static const UILowerString EffectorExecute, EffectorCancel, RunScript;
    };

    UIWidget();

    virtual bool IsA(const UITypeID type) const;                                   // [0] (Widget / Object)
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual void CopyPropertiesFrom(const UIBaseObject &rhs);
    virtual UIBaseObject *DuplicateObject() const;                                 // [27] (transient widgets are not duplicated)

    // --- geometry ------------------------------------------------------------------------------------------------------
    virtual void SetRect(const UIRect &);
    UIRect GetRect() const { return UIRect(mLocation.x, mLocation.y, mLocation.x + mSize.x, mLocation.y + mSize.y); }
    void GetRect(UIRect &out) const { out = GetRect(); }
    void GetWorldRect(UIRect &out) const;
    UIRect GetWorldRect() const;
    void GetWorldLocation(UIPoint &out) const;
    UIPoint GetWorldLocation() const;
    UIPoint GetLocationRelativeTo(const UIWidget &other) const;
    void SetLocation(const UIPoint &location, bool center = false);
    void SetLocation(UIScalar x, UIScalar y, bool center = false);
    const UIPoint &GetLocation() const { return mLocation; }
    virtual void SetSize(const UISize &);
    const UISize &GetSize() const { return mSize; }
    void SetMinimumSize(const UISize &);
    const UISize &GetMinimumSize() const { return mMinimumSize; }
    void SetMaximumSize(const UISize &);
    const UISize &GetMaximumSize() const { return mMaximumSize; }
    void SetMinimumScrollExtent(const UISize &);
    const UISize &GetMinimumScrollExtent() const { return mMinimumScrollExtent; }
    virtual void SetWidth(const UIScalar);
    UIScalar GetWidth() const { return mSize.x; }
    virtual void SetHeight(const UIScalar);
    UIScalar GetHeight() const { return mSize.y; }
    virtual void SetScrollLocation(const UIPoint &);
    const UIPoint &GetScrollLocation() const { return mScrollLocation; }
    virtual void SetScrollExtent(const UISize &);
    virtual void GetScrollExtent(UISize &extent) const { extent = mScrollExtent; }
    virtual void GetScrollSizes(UISize &pageSize, UISize &lineSize) const;
    void SetScrollSizes(const UISize &page, const UISize &line);
    const UISize &GetSizeIncrement() const { return mSizeIncrement; }
    void SetSizeIncrement(const UISize &);
    void ScrollToPoint(const UIPoint &);                                           // clamping set of the scroll location
    void EnsureRectVisible(const UIRect &);
    void Center(bool horizontal = true, bool vertical = true);                     // centres in the parent widget
    bool HitTest(const UIPoint &) const;
    virtual UIWidget *GetWidgetFromPoint(const UIPoint &, bool mustGetInput) const;

    // --- tooltips ------------------------------------------------------------------------------------------------------
    void SetTooltip(const UIString &, bool = true);                                // also refreshes the UIManager tooltip
    const UIString &GetTooltip() const { return mTooltip; }
    void SetLocalTooltip(const UIString &, bool = true);
    const UIString &GetLocalTooltip() const { return mLocalTooltip; }

    // the tooltip callback slot (widget +0xfc).  The object stored there has the text of the tooltip produced on demand: slot 0 of its vtable is called with the point
    // the radar mediator's sub-object at SwgCuiGroundRadar +0x88: getTooltip.  The widget does not own it and never copies it (the constructor clears it).
    class TooltipCallback
    {
    public:
        virtual ~TooltipCallback() {}
        virtual const UIString &getTooltip(const UIPoint &point) = 0;
    };
    void SetTooltipCallback(TooltipCallback *callback) { mTooltipCallback = callback; }       // *(widget + 0xfc) = callback
    TooltipCallback *GetTooltipCallback() const { return mTooltipCallback; }
    // vtable slot 39: the local tooltip for the pointer at `point`.  A widget with a callback asks it and keeps the answer as its local tooltip (assigned unless the
    // callback hands out the widget's own string); a widget without one answers its local tooltip as it is.  (UITable overrides the slot per cell.)
    const UIString &GetLocalTooltipAt(const UIPoint &point);

    // --- flags -----------------------------------------------------------------------------------------------------------
    bool HasAttribute(AttributeBitFlags flag) const { return (mAttributeBits & static_cast<unsigned>(flag)) != 0; }
    VisualState GetVisualState() const;
    virtual bool CanSelect() const;
    virtual void SetSelected(const bool);
    bool IsSelected() const { return HasAttribute(BF_Selected); }
    virtual void SetSelectable(const bool);
    bool IsSelectable() const { return HasAttribute(BF_Selectable); }
    virtual void SetTabRoot(const bool);
    bool IsTabRoot() const { return HasAttribute(BF_TabRoot); }
    void SetFocus();
    void SetEnabled(bool);
    bool IsEnabled() const { return HasAttribute(BF_Enabled); }
    virtual void SetVisible(bool);
    bool IsVisible() const { return HasAttribute(BF_Visible); }
    bool IsActivated() const { return HasAttribute(BF_Activated); }
    void SetActivated(bool);
    void ForceVisible(bool);
    bool WillDraw() const { return (mAttributeBits & (BF_Visible | BF_ForceVisible)) != 0; }
    bool IsUnderMouse() const { return HasAttribute(BF_UnderMouse); }
    virtual void SetUnderMouse(bool);
    bool IsDragable() const { return HasAttribute(BF_Dragable); }
    void SetDragable(bool);
    bool GetsInput() const { return HasAttribute(BF_GetsInput); }
    void SetGetsInput(bool);
    bool IsTransient() const { return HasAttribute(BF_Transient); }
    void SetTransient(bool);
    bool IsDropToParent() const { return HasAttribute(BF_DropToParent); }
    void SetDropToParent(bool);
    bool IsContextToParent() const { return HasAttribute(BF_ContextToParent); }
    void SetContextToParent(bool);
    bool IsDropFlagOk() const { return HasAttribute(BF_DropFlagOk); }
    void SetDropFlagOk(bool);
    bool IsUserMovable() const { return HasAttribute(BF_UserMovable); }
    void SetUserMovable(bool);
    bool IsUserDragScrollable() const { return HasAttribute(BF_UserDragScrollable); }
    void SetUserDragScrollable(bool);
    bool IsAbsorbsInput() const { return HasAttribute(BF_AbsorbsInput); }
    void SetAbsorbsInput(bool);
    bool IsUserResizable() const { return HasAttribute(BF_UserResizable); }
    void SetUserResizable(bool);
    bool IsContextCapable(bool primary) const { return HasAttribute(primary ? BF_ContextCapable : BF_ContextCapableAlternate); }
    void SetContextCapable(bool b, bool primary);
    virtual UIWidget *GetFocusedLeafWidget();
    bool IsUserModifying() const { return HasAttribute(BF_UserModifying); }

    // --- appearance values ------------------------------------------------------------------------------------------------
    void SetOpacity(float v) { mOpacity = v; }
    float GetOpacity() const { return mOpacity; }
    void SetOpacityRelativeMin(float v) { mOpacityRelativeMin = v; }
    float GetOpacityRelativeMin() const { return mOpacityRelativeMin; }
    float GetTextOpacityRelativeMin() const { return mTextOpacityRelativeMin; }
    // the opacity blend every render path inlines: (1 - min) * opacity + min, squared away below 0.2 when opacity < min
    static float ComputeRelativeOpacity(float opacity, float relativeMin)
    {
        float v = (1.0f - relativeMin) * opacity + relativeMin;
        if (opacity < relativeMin && opacity < 0.2f)
            v = v * opacity * 5.0f;
        return v;
    }
    void SetColor(const UIColor &, bool setChildren = false);
    UIColor GetColor() const { return mColor; }
    void SetRotation(float v) { mRotation = v; }
    float GetRotation() const { return mRotation; }
    void SetBackgroundColor(const UIColor &c) { mBackgroundColor = UIColor(c.r, c.g, c.b, mBackgroundColor.a); }
    const UIColor &GetBackgroundColor() const { return mBackgroundColor; }
    void SetBackgroundTint(const UIColor &c) { mBackgroundTint = c; }
    const UIColor &GetBackgroundTint() const { return mBackgroundTint; }
    void SetBackgroundOpacity(float f);                                            // clamped to [0,1], stored as alpha = (int)(f*255)
    float GetBackgroundOpacity() const;                                            // alpha * (1/255)

    // --- rendering -----------------------------------------------------------------------------------------------------------
    // fills the widget's background (BackgroundColor / BackgroundTint / the matching RStyle rectangle style) on `canvas`
    // `fallback` (a button's style set) is consulted when the widget has no style for its current state
    void RenderDefault(UICanvas &canvas, const UIWidgetRectangleStyles *fallback = nullptr) const;
    UIWidgetRectangleStyles *GetRectangleStyles() const { return mRectangleStyles; }
    UIDeformer *GetDeformer() const { return mDeformer; }                          // +f8 (the original holds a watcher; its +4 is this pointer)
    void SetDeformer(UIDeformer *deformer) { mDeformer = deformer; }

    // --- hierarchy helpers -------------------------------------------------------------------------------------------------
    UIWidget *GetParentWidget();
    const UIWidget *GetParentWidget() const;
    UIWidget *FindFirstDragableWidget();
    UIWidget *FindFirstContextCapableWidget(bool primary);

    // boundaries: extra hit-test regions (UIBoundary); the widget owns them
    void addBoundary(UIBoundary &);                                                // creates the set on first use
    void removeBoundary(UIBoundary &);                                             // the boundary is not deleted; an empty set is destroyed
    UIBoundary *findBoundary(const std::string &name);
    const UIBoundary *findBoundary(const std::string &name) const;

    // --- callbacks -----------------------------------------------------------------------------------------------------------
    void AddCallback(UIEventCallback *);
    void RemoveCallback(UIEventCallback *);
    bool HasCallback(UIEventCallback *) const;

    // --- packing (PackSize / PackLocation) --------------------------------------------------------------------------------------
    bool PackSelfSize();
    bool PackSelfLocation();
    void ResetPackSizeInfo();
    void ResetPackLocationInfo();
    const UIPacking::SizeInfo *getPackSize(int index) const;
    const UIPacking::LocationInfo *getPackLocation(int index) const { return (index >= 0 && index < 2) ? mPackLocations[index] : nullptr; }

    // --- hooks the concrete widgets / other packages override ----------------------------------------------------------------------
    virtual bool WantsMessage(const UIMessage &) const;
    virtual bool ProcessMessage(const UIMessage &);
    virtual void ProcessChildNotificationMessage(UIWidget *, const UIMessage &) {}   // [50] (a bare `ret 8`; added by UIDropdownbox overrides it)
    virtual UIStyle *GetStyle() const = 0;                                         // [51]
    virtual void Render(UICanvas &) const = 0;                                     // [52]
    // drag and drop
    // [53] (mov eax, [ecx+0x7c]; shr eax, 12; and eax, 1; ret 0xc): whether `dragged` (of `dragType`, at `point` local to this widget) may be dropped
    // here -- the DropFlagOk attribute, which the game's DragOver handlers set (CuiWidget3dPaperdoll overrides it)
    virtual bool IsDropOk(const UIWidget &dragged, const UIString &dragType, const UIPoint &point);
    // [54]: the object a drag of this widget carries.  `offset` (where the object's corner goes relative to the pointer) starts as -point; with a
    // CustomDragWidget that widget is returned and the offset centres it (a parentless one on the pointer, one in the tree keeps its place relative to the
    // pointer), clamped into [-size, 0]; without one the widget drags itself.  UITable, the 3D object viewers and the paperdoll
    // override it.
    virtual UIWidget *GetCustomDragWidget(const UIPoint &point, UIPoint &offset);
    // the DragAccepts property, parsed as a list (items separated by white space or ',', quoted with ' or "), names `dragType`
    // (compared ignoring ASCII case)
    bool AcceptsDragType(const UIString &dragType) const;
    // the list parser of AcceptsDragType (exposed for the tests)
    static void ParseDragList(const UIString &in, std::vector<UIString> &out);
    virtual void OnSizeChanged(const UISize &newSize, const UISize &oldSize);      // [55] (empty)
    virtual void OnLocationChanged(const UIPoint &newLocation, const UIPoint &oldLocation);   // [56] (empty)

    // user move / resize / drag scroll
    bool ProcessUserMessage(const UIMessage &);
    bool ProcessUserMouseMove(const UIMessage &);
    int GetUserModificationType(const UIPoint &) const;                            // a UserModificationType; UMT_NONE = 10

    // opaque (other-package) reference properties
    UIBaseObject *GetCursor() const { return mCursor; }
    // vtable +0x94; UITextbox overrides it: while the user moves / resizes the widget (+bc != 10) the cursor of that kind from
    // the cursor sets of the widget and its parents, else the widget's own cursor
    UICursor *GetMouseCursor() const;
    UICursor *GetCursorFromSet(int index) const;
    UIBaseObject *GetDragBadCursor() const { return mDragBadCursor; }
    UIBaseObject *GetDragGoodCursor() const { return mDragGoodCursor; }
    void SetCursor(UIBaseObject *cursor) { setReference(mCursor, cursor); }          // UITableHeader's resizer pages
    UIBaseObject *GetTooltipStyle() const { return mTooltipStyle; }
    UIBaseObject *GetPopupStyle() const { return mPopupStyle; }
    UIBaseObject *GetCursorSet() const { return mCursorSet; }
    UIBaseObject *GetCustomDragWidget() const { return mCustomDragWidget; }
    void SetCustomDragWidget(UIBaseObject *widget) { setReference(mCustomDragWidget, widget); }   // the widget a drag of this widget carries, e.g. the object icons' and the command browser's drag icon
    bool GetTooltipDelay() const { return mTooltipDelay; }

    // start / stop `effector` on this widget through the UIManager (a started effector is added even if it already runs on this
    // widget: the original passes allowDuplicates true)
    void ExecuteEffector(UIEffector &effector);
    void CancelEffector(UIEffector &effector);

protected:
    virtual ~UIWidget();
    bool SetAttribute(AttributeBitFlags attribute, bool value);
    void SendCallback(void (UIEventCallback::*f)(UIWidget *), const UILowerString &scriptPropertyName);
    void SendTreeRowExpansionToggledCallback(int row);                             // OnTreeRowExpansionToggled of every listener
    // the same with an explicit context widget: every listener is told about `context` instead of this widget
    void SendCallback(void (UIEventCallback::*f)(UIWidget *), UIWidget *context, const UILowerString &scriptPropertyName);
    // offers `msg` to every listener (OnMessage(context ? context : this, msg)); false as soon as one of them returns false
    bool SendUIMessageCallback(const UIMessage &msg, UIWidget *context = nullptr);
    void SendDataChangedCallback(const UILowerString &propertyName, const UIString &value);             // OnWidgetDataChanged for every listener
    void CancelEffector(const UILowerString &scriptPropertyName);                  // cancels the effectors named by <Name>Effector (this widget's and its style's)
    // tail: executes the script property and starts the effector named by `<scriptPropertyName>Effector` on `context` (the properties are read
    // from this widget, the style from the context's style: the original's mixed use of the two)
    void RunScriptAndEffector(UIWidget *context, const UILowerString &scriptPropertyName);

private:
    UIWidget(const UIWidget &);
    UIWidget &operator=(const UIWidget &);
    bool setPackProperty(bool isLocation, const UIString &value);
    void setReference(UIBaseObject *&member, UIBaseObject *value);

    float mOpacity;
    float mOpacityRelativeMin;
    float mTextOpacityRelativeMin;
    UIColor mColor;
    UIPoint mLocation;
    UISize mSize;
    UIPoint mScrollLocation;
    UISize mScrollExtent;
    float mRotation;
    UIBaseObject *mCursor;
    UIBaseObject *mDragBadCursor;
    UIBaseObject *mDragGoodCursor;
    UIString mTooltip;
    UIString mLocalTooltip;
    UIBaseObject *mTooltipStyle;
    std::vector<UIEventCallback *> *mCallbacks;
    unsigned int mAttributeBits;
    UIPacking::SizeInfo *mPackSizes[2];
    UIPacking::LocationInfo *mPackLocations[2];
    UIColor mBackgroundColor;
    UIColor mBackgroundTint;
    UIWidgetRectangleStyles *mRectangleStyles;
    UISize mMinimumSize;
    UISize mMaximumSize;
    UISize mMinimumScrollExtent;
    UISize mSizeIncrement;
    int mCurrentUserModificationType;
    UIPoint mUserModificationStartPoint;
    UIRect mUserModificationStartWidgetRect;
    UIBaseObject *mCursorSet;
    UIWidgetBoundaries *mBoundaries;
    UIBaseObject *mCustomDragWidget;
    UIBaseObject *mPopupStyle;
    UISize mScrollSizePage;
    UISize mScrollSizeLine;
    bool mTooltipDelay;
    UIDeformer *mDeformer;
    TooltipCallback *mTooltipCallback;      // +0xfc
};

#endif
