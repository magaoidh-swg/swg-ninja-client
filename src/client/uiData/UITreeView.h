// UITreeView.h -- a scrollable tree of text rows backed by a UIDataSourceContainer tree; the rows are cached in a tree of DataNode objects (the visible rows are
// the expanded nodes' children), with single / multiple row selection and expand / collapse by clicking the navigation icons or double clicking a row.
#ifndef SWG_CLIENT_UIDATA_UITREEVIEW_H
#define SWG_CLIENT_UIDATA_UITREEVIEW_H

#include "UIEventCallback.h"
#include "UINotification.h"
#include "UIWidget.h"

#include <list>

class UIDataSourceContainer;
class UITreeViewStyle;

class UITreeView : public UIWidget, public UINotification, public UINotificationServer, public UIEventCallback
{
public:
    class DataNode;

    static const char *const TypeName;   // "TreeView"

    // the properties of a data source container node the rows are made from
    struct DataProperties
    {
        static const UILowerString LocalText;
        static const UILowerString Text;
        static const UILowerString Underline;
        static const UILowerString Icon;
        static const UILowerString Expanded;
        static const UILowerString ColorIndex;
        static const UILowerString Selectable;
    };

    struct PropertyName
    {
        static const UILowerString DataSourceContainer;
        static const UILowerString ScrollWheelSelection;
        static const UILowerString SelectedRow;
        static const UILowerString SelectedRowCount;
        static const UILowerString SelectionAllowedMultiRow;
        static const UILowerString ShowIcon;
        static const UILowerString ShowNavigationIcons;
        static const UILowerString Style;
    };

    UITreeView();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual void Link();
    virtual void SetSize(const UISize &);
    virtual void GetScrollSizes(UISize &pageSize, UISize &lineSize) const;
    virtual bool ProcessMessage(const UIMessage &);
    virtual UIStyle *GetStyle() const;
    virtual void Render(UICanvas &) const;
    virtual void Notify(UINotificationServer *notifyingObject, UIBaseObject *contextObject, UINotification::Code code);
    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);

    void SetDataSourceContainer(UIDataSourceContainer *container, bool cache = true);
    UIDataSourceContainer *GetDataSourceContainer() const { return mDataSourceContainer; }
    void SetStyle(UITreeViewStyle *);
    UITreeViewStyle *GetTreeViewStyle() const { return mStyle; }

    bool IsRowSelected(long row) const;
    long GetLastSelectedRow() const;
    bool GetRowFromPoint(const UIPoint &pt, long &row, DataNode **node) const;
    DataNode *GetDataNodeAtRow(long row);
    UIDataSourceContainer *GetDataSourceContainerAtRow(long row);
    void SelectRow(long row);
    void AddRowSelection(long row);
    void RemoveRowSelection(long row);
    void ScrollToRow(int targetRow);

    void SetSelectionAllowedMultiRow(bool b) { mSelectionAllowedRowMultiple = b; }
    void SetSelectionMovesWithMouse(bool b);
    void SetSelectionFinalized(bool b) { mSelectionFinalized = b; }
    bool GetSelectionFinalized() const { return mSelectionFinalized; }

    bool SetNodeExpanded(DataNode &node, long row, bool expanded, bool applyToChildren = false);
    void SetAllRowsExpanded(bool expanded);
    DataNode *FindDataNodeByDataSource(const UIBaseObject &dataSource, int &row) const;
    void ExpandParentNodes(DataNode &node);
    void ClearData();

    // the rows below the root (the number of nodes of the cache tree, collapsed ones included); 0 without a cache
    long GetRowCount() const;

    const std::list<long> &GetSelectedRows() const { return *mSelectedRows; }
    long GetMouseDownRow() const { return mMouseDownRow; }
    long GetMouseDragLastRow() const { return mMouseDragLastRow; }
    const UISize &GetListExtent() const { return mListExtent; }
    const UIPoint &GetMouseMoveLastPoint() const { return mMouseMoveLastPoint; }
    bool IsMouseDown() const { return mMouseDown; }
    bool GetShowIcon() const { return mShowIcon; }
    bool GetShowNavigationIcons() const { return mShowNavigationIcons; }
    bool GetScrollWheelSelection() const { return mScrollWheelSelection; }
    bool GetSelectionAllowedRow() const { return mSelectionAllowedRow; }
    bool GetSelectionMovesWithMouse() const { return mSelectionMovesWithMouse; }
    bool IsSelectionMovingWithWheel() const { return mSelectionMovingWithWheel; }
    bool GetSelectionAllowedMultiRow() const { return mSelectionAllowedRowMultiple; }
    DataNode *GetDataCache() const { return mDataCache; }

protected:
    virtual ~UITreeView();

private:
    UITreeView(const UITreeView &);
    UITreeView &operator=(const UITreeView &);

    void updateExtent();
    void addRangeSelection(long one, long two);
    void removeRangeSelection(long one, long two);
    bool GetTotalRowExtents(int row, long &top, long &bottom);
    bool MoveStuff(long targetRow, bool changesSelection, bool shifted);
    void CacheData();
    void ToggleExpanded(int row, DataNode &node);

    UIDataSourceContainer *mDataSourceContainer;
    std::list<long> *mSelectedRows;
    bool mSelectionAllowedRow;
    bool mSelectionAllowedRowMultiple;
    bool mMouseDown;
    long mMouseDownRow;
    long mMouseDragLastRow;
    UIPoint mMouseMoveLastPoint;
    UISize mListExtent;
    UITreeViewStyle *mStyle;
    bool mSelectionMovesWithMouse;
    bool mSelectionMovingWithWheel;
    bool mSelectionFinalized;
    bool mShowIcon;
    bool mShowNavigationIcons;
    DataNode *mDataCache;
    bool mScrollWheelSelection;
    bool mCachingInProgress;
};

#endif
