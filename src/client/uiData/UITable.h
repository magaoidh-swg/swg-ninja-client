// UITable.h -- the table widget: columns and rows come from a UITableModel (typed cells, sortable); the widget lays the columns out (constant / proportional
// widths, resizable through a UITableHeader), draws grid lines and cells, and keeps a (multi-)row selection.
#ifndef SWG_CLIENT_UIDATA_UITABLE_H
#define SWG_CLIENT_UIDATA_UITABLE_H

#include "UIEventCallback.h"
#include "UINotification.h"
#include "UIWidget.h"

#include <vector>
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class UIData;
class UIDataSource;
class UIImage;
class UITableModel;
class UIText;

class UITable : public UIWidget, public UINotification, public UINotificationServer, public UIEventCallback
{
public:
    static const char *const TypeName;   // "Table"

    struct PropertyName
    {
        static const UILowerString TableModel, ColumnResizePolicy, SelectedRow, SelectedRowCount, SelectionAllowedRow, SelectionAllowedMultiRow,
            SelectionMultipleOnDrag, CellPadding, CellHeight, ColumnSizeDataSource, GridColorHorizontal, GridColorVertical, GridEdgeVertical, DefaultTextStyle,
            DefaultTextColor, SelectionColorBackground, SelectionColorRect, SelectionTextColor, ScrollWheelSelection;
    };

    typedef std::vector<float> FloatVector;
    typedef std::vector<long> LongVector;

    // one column's width record in the data source / the column vector (sizeof 0xc: bool +0, float +4, long +8)
    struct ColumnSizeInfo
    {
        struct PropertyName
        {
            static const UILowerString Constant, Proportion, Width;
        };

        bool constant;
        float proportion;
        long width;

        ColumnSizeInfo() : constant(false), proportion(0.0f), width(0) {}
        void updateFromData(const UIData &data);
        void updateData(UIData &data) const;
    };
    typedef std::vector<ColumnSizeInfo> ColumnSizeInfoVector;

    UITable();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual UIStyle *GetStyle() const;
    virtual void Render(UICanvas &) const;
    virtual void Notify(UINotificationServer *notifyingObject, UIBaseObject *contextObject, UINotification::Code code);
    virtual void SetSize(const UISize &);
    virtual bool ProcessMessage(const UIMessage &);
    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);
    virtual void Link();
    virtual void GetScrollSizes(UISize &pageSize, UISize &lineSize) const;

    void SetTableModel(UITableModel *model);
    UITableModel *GetTableModel() const { return mTableModel; }

    void SetGridColorHorizontal(const UIColor &c) { mGridColorHorizontal = c; }
    void SetGridColorVertical(const UIColor &c) { mGridColorVertical = c; }
    const UIColor &GetGridColorHorizontal() const { return mGridColorHorizontal; }
    const UIColor &GetGridColorVertical() const { return mGridColorVertical; }
    void SetCellPadding(const UISize &);
    void SetCellHeight(long height);
    const UISize &GetCellPadding() const { return mCellPadding; }
    long GetCellHeight() const { return mCellHeight; }

    bool IsRowSelected(long row) const;
    long GetLastSelectedRow() const;
    const LongVector &GetSelectedRows() const { return *mSelectedRows; }
    const LongVector &GetSelectedRowsInternal() const { return *mSelectedRowsInternal; }
    const UIColor &GetSelectionColorBackground() const { return mSelectionColorBackground; }
    const UIColor &GetSelectionColorRect() const { return mSelectionColorRect; }
    const UIColor &GetSelectionTextColor() const { return mSelectionTextColor; }
    const UIColor &GetDefaultTextColor() const { return mDefaultTextColor; }

    bool GetCellFromPoint(const UIPoint &pt, long *row, long *col) const;
    void SelectRow(long row);
    void AddRowSelection(long row);
    void RemoveRowSelection(long row);

    bool GetColumnWidth(int col, long &width) const;
    bool GetTotalColumnExtents(int col, long &x, long &width) const;
    bool ResizeColumns(int rightColumn, long dx);
    void ScrollToRow(int targetRow);

    void GetColumnWidthProportions(FloatVector &fv) const;
    bool RestoreColumnWidthProportions(const FloatVector &fv);
    // virtual slot 54 of UIWidget (in the base, not part of this reconstruction): the drag widget of the cell under `point`
    UIWidget *GetCustomDragWidget(const UIPoint &point, UIPoint &offset);
    // virtual slot 39 of UIWidget: the tooltip of the cell under `point`, else the widget's own
    const UIString &GetLocalTooltip(const UIPoint &pt) const;
    using UIWidget::GetLocalTooltip;

    void SetColumnSizeDataSource(UIDataSource *ds);
    UIDataSource *GetColumnSizeDataSource() const { return mColumnSizeDataSource; }
    const ColumnSizeInfoVector &GetColumnSizeInfo() const { return *mColumnSizes; }
    void SetColumnSizeInfo(const ColumnSizeInfoVector &csiv);
    long GetTotalColumnAvailableWidth() const;
    int GetRowCount() const;
    void SetIgnoreDataChanges(bool b) { mIgnoreDataChanges = b; }
    void SetIgnoreSortingChanges(bool b) { mIgnoreSortingChanges = b; }

    // state read-outs for the tests
    long GetCachedColumnCount() const { return mCachedColumnCount; }
    long GetCachedRowCount() const { return mCachedRowCount; }
    const UIPoint &GetTableExtent() const { return mTableExtent; }
    bool IsMouseDown() const { return mMouseDown; }
    const UIPoint &GetMouseDownCell() const { return mMouseDownCell; }
    const UIPoint &GetMouseDragLastCell() const { return mMouseDragLastCell; }
    const UIPoint &GetMouseMoveLastPoint() const { return mMouseMoveLastPoint; }
    bool GetSelectionAllowedRow() const { return mSelectionAllowedRow; }
    bool GetSelectionAllowedMultiRow() const { return mSelectionAllowedRowMultiple; }
    bool GetSelectionMultipleOnDrag() const { return mSelectionMultipleOnDrag; }
    bool GetScrollWheelSelection() const { return mScrollWheelSelection; }
    bool GetGridEdgeVertical() const { return mGridEdgeVertical; }

protected:
    virtual ~UITable();

private:
    UITable(const UITable &);
    UITable &operator=(const UITable &);

    void refreshCellData();
    void updateCellCounts();
    void updateExtent();
    void updateColumnWidths();
    int updateColumnSizeInfo();
    void updateColumnSizeDataSource();
    void addRangeSelection(long one, long two);
    void removeRangeSelection(long one, long two);
    bool GetTotalRowExtents(int row, long &top, long &bottom) const;
    int GetLogicalDataRowIndex(int row) const;
    bool MoveStuff(long targetRow, bool changesSelection, bool shifted);
    void handleTextFlags(int flags, UIText *text) const;

    UITableModel *mTableModel;
    UIColor mGridColorHorizontal;
    UIColor mGridColorVertical;
    long mCellHeight;
    UISize mCellPadding;
    ColumnSizeInfoVector *mColumnSizes;
    long mCachedColumnCount;
    long mCachedRowCount;
    UIText *mDefaultRendererText;
    UIImage *mDefaultRendererImage;
    LongVector *mSelectedRows;
    LongVector *mSelectedRowsInternal;
    bool mSelectionAllowedRow;
    bool mSelectionAllowedRowMultiple;
    UIColor mSelectionColorBackground;
    UIColor mSelectionColorRect;
    UIColor mSelectionTextColor;
    UIColor mDefaultTextColor;
    bool mMouseDown;
    UIPoint mMouseDownCell;
    UIPoint mMouseDragLastCell;
    UIPoint mMouseMoveLastPoint;
    bool mSelectionChangeInProgress;
    UIPoint mTableExtent;
    bool mSelectionMultipleOnDrag;
    UIDataSource *mColumnSizeDataSource;
    bool mUpdatingColumnWidths;
    bool mScrollWheelSelection;
    bool mIgnoreDataChanges;
    bool mGridEdgeVertical;
    bool mIgnoreSortingChanges;
};

SWG_ORIGINAL_LAYOUT(sizeof(UITable::ColumnSizeInfo) == 0xc, "ColumnSizeInfo is 0xc bytes in the original vector");

#endif
