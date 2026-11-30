// UIVolumePage.h -- the grid page of the UI library: lays its visible widget children out left to right in fixed size cells (CellSize / CellPadding), wrapping at
// the page width, with an optional fixed cell count, vertical alignment and single / multiple selection of the children.
//
// THIS CLASS BELONGS TO THE UI LIBRARY, NOT TO THE HUD TOOLBAR LIBRARY: the UI library has no UIVolumePage,
// but the toolbar (volumePage, volumeKeyBindings) and the buff window (VolumePage) bind to it, so a working grid page is provided here
// (src/client/swgUserInterface/toolbar/widgets) until the UI library gets one.  If UIVolumePage is added to src/client/ui, delete this directory's
// copy (the toolbar sources only use the public interface below).
// Virtual slot order of the original: InsertChildAfter 57, InsertChildBefore 58, Pack 59, Clear 60.
// ProcessMessage handles the cell under a mouse press (FindCell), the arrow key navigation (GetLastSelectedIndex,
// FindChildCell, FindCell(index)), the control / shift selection rules, EnsureChildVisible and the button-drag selection
// (flag +0x170, MouseMove).
#ifndef SWG_CLIENT_SWGUSERINTERFACE_TOOLBAR_WIDGETS_UIVOLUMEPAGE_H
#define SWG_CLIENT_SWGUSERINTERFACE_TOOLBAR_WIDGETS_UIVOLUMEPAGE_H

#include "UIEventCallback.h"
#include "UILoaderExtension.h"
#include "UIPage.h"

class UIRectangleStyle;

class UIVolumePage : public UIPage, public UIEventCallback
{
public:
    struct PropertyName
    {
        static const UILowerString CellSize;
        static const UILowerString CellPadding;
        static const UILowerString CellMax;
        static const UILowerString CellCount;
        static const UILowerString CellCountFixed;
        static const UILowerString CellForceDragable;
        static const UILowerString CellDragAccepts;
        static const UILowerString CellSelectable;
        static const UILowerString MultiSelection;
        static const UILowerString CellAlignmentV;
        static const UILowerString CellAlignmentH;
        static const UILowerString CellSelectionOverlay;
        static const UILowerString CellSelectionOverlayOpacity;
        static const UILowerString DoNotOverrideMaximumSize;
    };

    enum VerticalAlignment { VA_Top, VA_Center, VA_Bottom };
    enum HorizontalAlignment { HA_Left, HA_Center, HA_Right };

    static const char *const TypeName;                                            // "VolumePage"

    UIVolumePage();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual void CopyPropertiesFrom(const UIBaseObject &rhs);
    virtual bool AddChild(UIBaseObject *);
    virtual bool RemoveChild(UIBaseObject *);
    virtual bool MoveChild(UIBaseObject *, ChildMovementDirection);
    virtual bool InsertChildBefore(UIBaseObject *childToAdd, const UIBaseObject *childToPrecede);
    virtual bool InsertChildAfter(UIBaseObject *childToAdd, const UIBaseObject *childToSucceed);
    virtual void Pack();
    virtual void Clear();
    virtual void SetSize(const UISize &);
    virtual void Render(UICanvas &) const;
    virtual bool ProcessMessage(const UIMessage &);                               // the mouse part
    virtual void GetScrollSizes(UISize &pageSize, UISize &lineSize) const;

    // UIEventCallback (the page listens to its children)
    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);
    virtual void OnShow(UIWidget *context);
    virtual void OnHide(UIWidget *context);
    virtual void OnHoverIn(UIWidget *context);
    virtual void OnHoverOut(UIWidget *context);

    long GetCellMax() const { return mCellMax; }
    long GetWidgetCount() const { return mWidgetCount; }
    void SetCellMax(long value) { mCellMax = value; }
    const UISize &GetCellCount() const { return mCellCount; }
    const UISize &GetCellCountFixed() const { return mCellCountFixed; }
    void SetCellCountFixed(const UISize &count);
    const UISize &GetCellSize() const { return mCellSize; }
    void SetCellSize(const UISize &size);
    const UISize &GetCellPadding() const { return mCellPadding; }
    void SetCellPadding(const UISize &padding);
    UIWidget *GetLastSelectedChild() const { return mLastSelectedChild; }
    void GetSelection(UIWidgetVector &selection) const;
    int GetLastSelectedIndex() const;
    void SetSelectionIndex(int index);
    void SetSelection(UIWidget *child, bool clearPreviousSelections = true);
    void SetMultiSelection(bool b);
    bool GetMultiSelection() const { return mMultiSelection; }
    bool GetDoMultiSelection() const { return mDoMultiSelection; }             // +0x15d: true inside the callback of a shift click's added cell
    bool GetCellForceDragable() const { return mCellForceDragable; }
    VerticalAlignment GetCellAlignmentVertical() const { return mCellAlignmentVertical; }
    HorizontalAlignment GetCellAlignmentHorizontal() const { return mCellAlignmentHorizontal; }
    UIWidget *FindCell(int index) const;
    UIWidget *FindCell(const UIPoint &point, bool clip) const;                    // the widget cell hit by a point (page coordinates); clip pins the point into the edge cells
    void EnsureChildVisible(const UIWidget &child);                               // scrolls the page so that the child (with the cell padding) is in view
    int FindCellIndex(const UIWidget &child) const;
    UIPoint FindChildCell(int index) const;
    bool OptimizeChildSpacing(int count);

    static bool FindVerticalAlignment(const char *name, VerticalAlignment &va);
    static bool FindHorizontalAlignment(const char *name, HorizontalAlignment &ha);
    static bool FormatVerticalAlignment(VerticalAlignment va, UIString &value);
    static bool FormatHorizontalAlignment(HorizontalAlignment ha, UIString &value);

    // registers the "VolumePage" tag with UILoaderSetup (UILoaderSetup::registerExtension); idempotent
    static void registerLoader();

protected:
    virtual ~UIVolumePage();

private:
    UIVolumePage(const UIVolumePage &);
    UIVolumePage &operator=(const UIVolumePage &);

    UISize mCellSize;                         // default (32, 32)
    UISize mCellPadding;                      // default (2, 2)
    UISize mCellCount;
    UISize mCellCountFixed;
    long mCellMax;                            // +0x14c, default 16384
    long mWidgetCount;                        // +0x150
    bool mPackingRecursionGuard;              // +0x154
    bool mCallbackForwardingRecursionGuard;   // +0x2d (of the UIEventCallback sub-object)
    UIWidget *mLastSelectedChild;
    bool mMultiSelection;                     // +0x15c, default true
    bool mDoMultiSelection;                   // +0x15d: true only while a shift-click is being applied
    bool mCellForceDragable;
    bool mCellSelectable;
    VerticalAlignment mCellAlignmentVertical;       // default top
    HorizontalAlignment mCellAlignmentHorizontal;   // default center
    UIRectangleStyle *mCellSelectionOverlay;
    float mCellSelectionOverlayOpacity;       // default 0.5
    bool mDoNotOverrideMaximumSize;
    bool mMouseDown;                          // +0x170: a left button press on a selectable page is being dragged over the cells
};

#endif
