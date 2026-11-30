// UIPage.h -- the container widget: ordered children, tab order, keyboard focus, page packing ("Pack"/"DoNotPackChildren").
//
// reconstructed the input path: ProcessMessage, the mouse routing, ReleaseMouseLock, tab navigation
// the default / cancel button search.  Still UNIMPLEMENTED: the "testpopupds" debug popup of ContextRequest.
#ifndef SWG_CLIENT_UI_UIPAGE_H
#define SWG_CLIENT_UI_UIPAGE_H

#include "UIWidget.h"

class UIButton;

class UIPage : public UIWidget
{
public:
    typedef std::vector<UIWidget *> UIWidgetList;
    static const char *const TypeName;       // "Page"

    struct PropertyName
    {
        static const UILowerString DoNotPackChildren;   // "DoNotPackChildren"
    };
    struct MethodName
    {
        static const UILowerString Pack;                // "Pack"
    };

    enum PageAttributeFlags
    {
        PA_Initialize = 0,
        PA_WidgetVectorDirty = 1,
        PA_PackDirty = 2,
        PA_DoNotPackChildren = 4
    };

    UIPage();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void ResetLocalizedStrings();
    virtual bool AddChild(UIBaseObject *);
    virtual bool RemoveChild(UIBaseObject *);
    virtual void SelectChild(UIBaseObject *);
    virtual UIBaseObject *GetChild(const char *childName) const;
    virtual void GetChildren(UIObjectList &) const;
    virtual unsigned long GetChildCount() const;
    virtual void MinimizeResources();
    virtual bool CanChildMove(UIBaseObject *, ChildMovementDirection);
    virtual bool MoveChild(UIBaseObject *, ChildMovementDirection);
    virtual void Link();
    virtual void SetScrollExtent(const UISize &);
    virtual bool CanSelect() const;
    virtual void SetSelected(const bool);
    virtual void SetUnderMouse(bool);
    virtual UIWidget *GetFocusedLeafWidget();
    virtual UIWidget *GetWidgetFromPoint(const UIPoint &, bool mustGetInput) const;
    virtual bool ProcessMessage(const UIMessage &);
    virtual UIStyle *GetStyle() const { return nullptr; }
    virtual void Render(UICanvas &) const;
    virtual void OnSizeChanged(const UISize &, const UISize &);
    virtual bool InsertChildBefore(UIBaseObject *childToAdd, const UIBaseObject *childToPrecede);
    virtual bool InsertChildAfter(UIBaseObject *childToAdd, const UIBaseObject *childToSucceed);
    virtual void Pack();
    virtual void Clear();

    void PackIfDirty();
    void ForcePackChildren();
    void AddOverlay(UIWidget *);
    void RemoveOverlay(UIWidget *);
    void GetWidgetList(UIWidgetList &) const;
    // the child render loop: draws `widgets` back to front on `canvas` (PushState / per-child setup / PopState). A non-null button scratch
    // vector (UIPage::Render passes +0x10c) turns on the button phases; UITabSet::Render and pass null.
    static void RenderObjects(UICanvas &canvas, const UIWidgetList &widgets, UIWidgetList *buttonScratch = nullptr);
    bool CanSelectForTab() const;
    // offers a mouse message to the widgets of `controls` (the page's input routing: hit test, mouse enter / exit, press focus, mouse lock) and
    // returns whether one of them handled it; UNIMPLEMENTED with the rest of the page input path (UIPage::ProcessMessage): reported, false
    bool ProcessMouseMessageUsingControlSet(const UIMessage &msg, const UIObjectList &controls, bool &childWasHit);
    void ReleaseMouseLock(const UIPoint &point);
    void UpdateUnderMouse(const UIPoint &point);                                   // the hover refresh of UIManager::Notify
    UIButton *FindDefaultButton(bool recurse) { return FindButton(true, recurse); }
    UIButton *FindCancelButton(bool recurse) { return FindButton(false, recurse); }
    void MoveKeyboardFocus(bool forward);                                          // SelectChild of the next / previous tabbable widget
    void ChangeFocusOrder(UIWidget *insertBefore, UIWidget *child);
    const UIObjectList &GetChildrenRef() const { return *mObjects; }
    const UIObjectList &GetTabOrder() const { return *mTabOrder; }
    void SetPackDirty(bool b) const { SetPageAttribute(PA_PackDirty, b); }
    void SetDoNotPackChildren(bool b) const { SetPageAttribute(PA_DoNotPackChildren, b); }
    bool GetDoNotPackChildren() const { return HasPageAttribute(PA_DoNotPackChildren); }
    bool HasPageAttribute(PageAttributeFlags f) const { return (mPageAttributeFlags & static_cast<int>(f)) != 0; }
    bool SetPageAttribute(PageAttributeFlags flag, bool value) const;
    const UIBaseObject *GetCodeData() const { return mCodeData; }
    const UIWidget *GetWidgetWithKeyboardFocus() const { return mWidgetWithKeyboardFocus; }
    const UIWidget *GetWidgetWithMouseLock() const { return mWidgetWithMouseLock; }

protected:
    virtual ~UIPage();
    UIWidgetList &GetWidgetVector() const;                                         // rebuilds the cache when dirty
    void SetWidgetWithMouseLock(UIWidget *widget);                                 // used by UISliderbase to hand the mouse to its thumb

private:
    UIPage(const UIPage &);
    UIPage &operator=(const UIPage &);
    void BuildWidgetVector() const;
    UIWidget *GetNextTabbable(UIWidget *current);
    UIWidget *GetPreviousTabbable(UIWidget *current);
    void ProcessTab(const UIMessage &msg, bool allowParent);
    UIButton *FindButton(bool defaultButton, bool recurse);
    void CleanUpFocusHandles();
    void appendChildCommon(UIBaseObject *child);
    void RenderChildren(UICanvas &, const UIWidgetList &) const;

    UIObjectList *mObjects;
    UIObjectList *mTabOrder;
    UIWidgetList *mScratchVector;
    UIWidget *mWidgetWithKeyboardFocus;
    UIWidget *mWidgetWithMouseLock;
    UIWidget *mWidgetUnderMouse;
    mutable UIWidgetList *mWidgets;
    mutable int mPageAttributeFlags;
    UIBaseObject *mCodeData;
};

#endif
