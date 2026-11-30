// UITableHeader.h -- the header row of a UITable: one button per column (sorting the table on a click) and a thin resizer page between two columns (dragging it
// resizes the columns around it).
#ifndef SWG_CLIENT_UIDATA_UITABLEHEADER_H
#define SWG_CLIENT_UIDATA_UITABLEHEADER_H

#include "UIEventCallback.h"
#include "UINotification.h"
#include "UIPage.h"

class UIButton;
class UIButtonStyle;
class UICursor;
class UIImageStyle;
class UITable;

class UITableHeader : public UIPage, public UINotification, public UIEventCallback
{
public:
    static const char *const TypeName;   // "TableHeader"

    struct PropertyName
    {
        static const UILowerString Table, ButtonStyle, ImageSortUp, ImageSortDown, CursorResize, PadFront, PadBack;
    };

    UITableHeader();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual UIStyle *GetStyle() const;
    virtual void Render(UICanvas &) const;
    virtual bool ProcessMessage(const UIMessage &);
    virtual void Link();
    virtual void SetSize(const UISize &);
    virtual void Notify(UINotificationServer *notifyingObject, UIBaseObject *contextObject, UINotification::Code code);
    virtual void OnButtonPressed(UIWidget *context);
    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);

    void SetTable(UITable *table);
    UITable *GetTable() const { return mTable; }
    void SetButtonStyle(UIButtonStyle *style);
    UIButtonStyle *GetButtonStyle() const { return mButtonStyle; }
    void SetImageSortUp(UIImageStyle *style);
    UIImageStyle *GetImageSortUp() const { return mImageSortUp; }
    void SetImageSortDown(UIImageStyle *style);
    UIImageStyle *GetImageSortDown() const { return mImageSortDown; }
    void SetCursorResize(UICursor *cursor);
    UICursor *GetCursorResize() const { return mCursorResize; }

    bool GetPadFront() const { return mPadFront; }
    bool GetPadBack() const { return mPadBack; }
    bool IsDividerButtonDown() const { return mDividerButtonDown; }
    long GetDividerColumnRight() const { return mDividerColumnRight; }
    const UIPoint &GetLastDragPoint() const { return mLastDragPoint; }

protected:
    virtual ~UITableHeader();

private:
    UITableHeader(const UITableHeader &);
    UITableHeader &operator=(const UITableHeader &);

    void ClearHeaderChildren();
    void RecreateButtons(bool force);
    void UpdateButtonLayout();
    void UpdateButtonLabels();

    UITable *mTable;
    UIButtonStyle *mButtonStyle;
    UIImageStyle *mImageSortUp;
    UIImageStyle *mImageSortDown;
    UICursor *mCursorResize;
    long mResizerWidth;
    bool mDividerButtonDown;
    long mDividerColumnRight;
    UIPoint mLastDragPoint;
    bool mPadFront;
    bool mPadBack;
    bool mHasRecreated;
};

#endif
