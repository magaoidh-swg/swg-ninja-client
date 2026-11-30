// UIDropdownbox.h -- a single-row selector that pops a list box open below itself; the selected row is the row of a data source.
#ifndef SWG_CLIENT_UIMENU_UIDROPDOWNBOX_H
#define SWG_CLIENT_UIMENU_UIDROPDOWNBOX_H

#include "UINotification.h"
#include "UITemplateCache.h"
#include "UIWidget.h"

class UIData;
class UIDataSource;
class UIDropdownboxStyle;
class UIListbox;
class UITemplate;

class UIDropdownbox : public UIWidget, public UINotification
{
public:
    static const char *const TypeName;   // "Dropdownbox"

    struct PropertyName
    {
        static const UILowerString DataSource;
        static const UILowerString OnSelect;
        static const UILowerString SelectedItem;        // "SelectedItem.<property>" reads / writes the selected data row
        static const UILowerString SelectedItemIndex;
        static const UILowerString Style;
        static const UILowerString Template;
        static const UILowerString OpenSound;
        static const UILowerString CloseSound;
    };

    UIDropdownbox();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual void MinimizeResources();
    virtual void SetSelected(const bool);
    virtual bool ProcessMessage(const UIMessage &);
    virtual void ProcessChildNotificationMessage(UIWidget *child, const UIMessage &msg);
    virtual UIStyle *GetStyle() const;
    virtual void Render(UICanvas &) const;
    // UINotification
    virtual void Notify(UINotificationServer *, UIBaseObject *, UINotification::Code);

    void SetDataSource(UIDataSource *);
    UIDataSource *GetDataSource() const { return mDataSource; }
    void SetTemplate(UIBaseObject *);
    UIBaseObject *GetTemplate() const { return mTemplate; }
    void SetStyle(UIDropdownboxStyle *);
    UIDropdownboxStyle *GetDropdownboxStyle() const { return mStyle; }
    void SetSelectedItemIndex(long index) { mSelection = index; }
    long GetSelectedItemIndex() const { return mSelection; }
    UIListbox *GetPopupListbox() const { return mListbox; }

    void CreatePopup();
    void DestroyPopup();

protected:
    virtual ~UIDropdownbox();

private:
    void RenderSelectedRow(UICanvas &) const;                                      // the tail of (was waiting for UITemplate / UITemplateCache)
    UIDropdownbox(const UIDropdownbox &);
    UIDropdownbox &operator=(const UIDropdownbox &);

    UIDropdownboxStyle *mStyle;
    UIBaseObject *mScrollbar;
    UIListbox *mListbox;
    UIDataSource *mDataSource;
    UIBaseObject *mTemplate;
    mutable UITemplateCache mTemplateCache;
    long mSelection;
};

#endif
