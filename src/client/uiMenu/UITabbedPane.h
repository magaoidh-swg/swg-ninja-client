// UITabbedPane.h -- a row of tab buttons (one per UIData child of a UIDataSource) that shows exactly one widget of a target page: the chat window tabs.
#ifndef SWG_CLIENT_UIMENU_UITABBEDPANE_H
#define SWG_CLIENT_UIMENU_UITABBEDPANE_H

#include "UIEventCallback.h"
#include "UINotification.h"
#include "UIPage.h"

#include <string>

class UIButton;
class UIData;
class UIDataSource;
class UIImageStyle;
class UITabbedPaneStyle;

class UITabbedPane : public UIPage, public UIEventCallback, public UINotification
{
public:
    static const char *const TypeName;   // "TabbedPane"

    struct PropertyName
    {
        static const UILowerString TargetPage;
        static const UILowerString DataSource;
        static const UILowerString ActiveTab;
        static const UILowerString Style;
    };

    // the property names a tab's UIData is read with (0x19827c ..)
    struct DataProperties
    {
        static const UILowerString DATA_CONTEXT_CAPABLE;     // = UIWidget "ContextCapable"
        static const UILowerString DATA_CONTEXT_TO_PARENT;   // = UIWidget "ContextToParent"
        static const UILowerString DATA_DRAGTYPE;            // = UIWidget "DragType"
        static const UILowerString DATA_DROP_TO_PARENT;      // = UIWidget "DropToParent"
        static const UILowerString DATA_EXTRA_PROPS;         // "DATA_EXTRA_PROPS"
        static const UILowerString DATA_ICON_COLOR;          // "IconColor"
        static const UILowerString DATA_ICON_PATH;           // "IconPath"
        static const UILowerString DATA_NAME;                // "Name"
        static const UILowerString DATA_TARGET;              // "Target"
        static const UILowerString Text;                     // UIButton "Text"
        static const UILowerString LocalText;                // UIButton "LocalText"
    };

    UITabbedPane();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual void Link();
    virtual UIStyle *GetStyle() const;
    virtual void SetSize(const UISize &);
    virtual void SetScrollLocation(const UIPoint &);
    virtual UIWidget *GetWidgetFromPoint(const UIPoint &, bool mustGetInput) const;   // always asks without "must get input"

    // UIEventCallback
    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);
    virtual void OnButtonPressed(UIWidget *context);
    // UINotification
    virtual void Notify(UINotificationServer *, UIBaseObject *, UINotification::Code);

    void SetStyle(UITabbedPaneStyle *);
    UITabbedPaneStyle *GetTabbedPaneStyle() const { return mStyle; }
    void SetDataSource(UIDataSource *);
    UIDataSource *GetDataSource() const { return mDataSource; }
    void SetTargetPage(UIPage *);

    long GetTabCount() const;
    long GetActiveTab() const { return mActiveTab; }
    void SetActiveTab(long index);
    void SetActiveTab(const std::string &name);                                    // case-insensitive tab name
    UIData *GetTabData(long index) const;
    bool GetTabName(long index, std::string &name) const;
    long GetTabFromPoint(const UIPoint &) const;
    long FindTabIndex(const UIButton &button);
    UIButton *GetTabButton(long index);
    UIWidget *GetActiveWidget() const;
    UIData *AppendTab(const UIString &localLabel, UIWidget *tabTarget);
    void Clear();
    void RecreateButtons();
    void SetButtonIcon(int index, UIBaseObject *icon);
    void SetButtonIconColor(int index, const UIColor &color);
    void SetButtonText(int index, const UIString &text);
    // the page / line sizes a scroll button should use (`ret 0x10`: four stack parameters): rightLeft is true for the "scroll towards the end"
    void GetScrollSizes(UISize &pageSize, UISize &lineSize, bool rightLeft, bool downUp = false) const;

protected:
    virtual ~UITabbedPane();

private:
    UITabbedPane(const UITabbedPane &);
    UITabbedPane &operator=(const UITabbedPane &);
    void LayoutButtons();

    UITabbedPaneStyle *mStyle;
    long mActiveTab;
    UIDataSource *mDataSource;
    UIPage *mTargetPage;
    bool mCallbackForwardingRecursionGuard;
    bool mIgnoreDataChange;
    mutable bool mDirtySemaphore;
};

#endif
