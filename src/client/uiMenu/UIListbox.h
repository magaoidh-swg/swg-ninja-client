// UIListbox.h -- a scrolling list of rows made from a template: the rows are the UIData children of a data source, each drawn as an instance of a UITemplate
// (cached per row); one row is selected, a mouse drag selects and auto-scrolls. The pop-up list of a UIDropdownbox is a UIListbox.
#ifndef SWG_CLIENT_UIMENU_UILISTBOX_H
#define SWG_CLIENT_UIMENU_UILISTBOX_H

#include "UINotification.h"
#include "UITemplateCache.h"
#include "UIWidget.h"

class UIData;
class UIDataSource;
class UIListboxStyle;
class UITemplate;

class UIListbox : public UIWidget, public UINotification
{
public:
    static const char *const TypeName;   // "Listbox"

    struct PropertyName
    {
        static const UILowerString AutoScrollSpeed, DataSource, OnSelect, OnDoubleClick, SelectedItem, SelectedItemIndex, Style, Template;
    };

    UIListbox();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void Notify(UINotificationServer *notifyingObject, UIBaseObject *contextObject, UINotification::Code code);
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual void GetScrollExtent(UISize &out) const;
    virtual void GetScrollSizes(UISize &pageSize, UISize &lineSize) const;
    virtual bool ProcessMessage(const UIMessage &);
    virtual UIStyle *GetStyle() const;
    virtual void Render(UICanvas &) const;
    virtual void MinimizeResources();

    void SetDataSource(UIDataSource *);
    UIDataSource *GetDataSource() const { return mDataSource; }
    void SetTemplate(UITemplate *);
    UITemplate *GetTemplate() const { return mTemplate; }
    void SetStyle(UIListboxStyle *);
    UIListboxStyle *GetListboxStyle() const { return mStyle; }
    void SetSelectionIndex(long);
    long GetSelectionIndex() const { return mSelection; }
    UIData *GetSelectedDataItem() const { return mSelectedDataObject; }
    UIData *GetSelectedItem() const;
    void ScrollTo(long);

    long GetAutoScroll() const { return mAutoScroll; }
    float GetAutoScrollSpeed() const { return mAutoScrollSpeed; }
    const UIPoint &GetLastMousePosition() const { return mLastMousePosition; }
    bool IsMouseDown() const { return mMouseDown; }
    const UITemplateCache &GetTemplateCache() const { return mTemplateCache; }
    UITemplateCache &GetTemplateCache() { return mTemplateCache; }

protected:
    virtual ~UIListbox();

private:
    UIListbox(const UIListbox &);
    UIListbox &operator=(const UIListbox &);

    void UpdateSelectionDataItemFromIndex();
    void UpdateSelectionIndexFromDataItem();

    UIListboxStyle *mStyle;
    UIDataSource *mDataSource;
    UITemplate *mTemplate;
    long mSelection;
    UIData *mSelectedDataObject;
    long mAutoScroll;
    float mAutoScrollSpeed;
    UIPoint mLastMousePosition;
    mutable UITemplateCache mTemplateCache;
    mutable long mSelectedItemsAllocatedSize;
    bool mMouseDown;
    mutable bool *mSelectedItems;
};

#endif
