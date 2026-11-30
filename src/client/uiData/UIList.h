// UIList.h -- a scrollable list of text rows backed by a UIDataSource, with single / multiple row selection.
#ifndef SWG_CLIENT_UIDATA_UILIST_H
#define SWG_CLIENT_UIDATA_UILIST_H

#include "UIEventCallback.h"
#include "UINotification.h"
#include "UIWidget.h"

#include <list>

class UIData;
class UIDataSource;
class UIListStyle;

class UIList : public UIWidget, public UINotification, public UINotificationServer, public UIEventCallback
{
public:
    static const char *const TypeName;   // "List"

    struct DataProperties
    {
        static const UILowerString LOCALTEXT;
        static const UILowerString TEXT;
    };

    struct PropertyName
    {
        static const UILowerString DataSource, SelectedRow, SelectedRows, SelectedRowCount, SelectedItem, SelectionAllowedMultiRow, Style, ScrollWheelSelection,
            OnSelectionChanged, RenderSeperatorLines;
    };

    UIList();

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

    void SetDataSource(UIDataSource *);
    UIDataSource *GetDataSource() const { return mDataSource; }
    void SetStyle(UIListStyle *);
    UIListStyle *GetListStyle() const { return mStyle; }

    bool IsRowSelected(long row) const;
    long GetLastSelectedRow() const;
    bool GetRowFromPoint(const UIPoint &pt, long &row) const;
    void SelectRow(long row);
    void AddRowSelection(long row);
    void RemoveRowSelection(long row);
    void ScrollToRow(int targetRow);

    UIData *GetDataAtRow(long row) const;
    int GetRowCount() const;
    void UpdateFromStyle();

    void SetSelectionAllowedMultiRow(bool b) { mSelectionAllowedRowMultiple = b; }
    void SetSelectionMovesWithMouse(bool b);
    void SetSelectionFinalized(bool b) { mSelectionFinalized = b; }
    bool GetSelectionFinalized() const { return mSelectionFinalized; }
    void SetRenderSeperatorLines(bool b) { mRenderSeperatorLines = b; }
    bool GetRenderSeperatorLines() const { return mRenderSeperatorLines; }
    void SetScrollWheelSelection(bool b) { mScrollWheelSelection = b; }

    void Clear();
    void AddRow(const UIString &localizedString, const UINarrowString &name);
    bool RemoveRow(long row);
    bool GetLocalText(int row, UIString &text) const;
    bool SetLocalText(int row, const UIString &text);
    bool GetText(int row, UINarrowString &text) const;

    const std::list<long> &GetSelectedRows() const { return *mSelectedRows; }
    long GetMouseDownRow() const { return mMouseDownRow; }
    long GetMouseDragLastRow() const { return mMouseDragLastRow; }
    const UISize &GetListExtent() const { return mListExtent; }
    const UIPoint &GetMouseMoveLastPoint() const { return mMouseMoveLastPoint; }
    bool GetSelectionAllowedRow() const { return mSelectionAllowedRow; }
    bool GetSelectionAllowedMultiRow() const { return mSelectionAllowedRowMultiple; }
    bool IsMouseDown() const { return mMouseDown; }
    bool GetSelectionMovesWithMouse() const { return mSelectionMovesWithMouse; }
    bool IsSelectionMovingWithWheel() const { return mSelectionMovingWithWheel; }
    bool GetScrollWheelSelection() const { return mScrollWheelSelection; }
    bool IsSuppressingSelectionChangedCallback() const { return mSuppressSelectionChangedCallback; }

protected:
    virtual ~UIList();

private:
    UIList(const UIList &);
    UIList &operator=(const UIList &);

    void updateExtent();
    bool GetTotalRowExtents(int row, long &top, long &bottom) const;
    bool MoveStuff(long targetRow, bool changesSelection, bool shifted);
    void addRangeSelection(long one, long two);
    void removeRangeSelection(long one, long two);
    void sendSelectionChanged();

    UIDataSource *mDataSource;
    std::list<long> *mSelectedRows;
    bool mSelectionAllowedRow;
    bool mSelectionAllowedRowMultiple;
    bool mMouseDown;
    long mMouseDownRow;
    long mMouseDragLastRow;
    UIPoint mMouseMoveLastPoint;
    UISize mListExtent;
    UIListStyle *mStyle;
    bool mSelectionMovesWithMouse;
    bool mSelectionMovingWithWheel;
    bool mSelectionFinalized;
    bool mScrollWheelSelection;
    bool mSuppressSelectionChangedCallback;
    bool mRenderSeperatorLines;
};

#endif
