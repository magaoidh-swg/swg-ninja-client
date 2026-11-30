// UIPopupMenu.h -- a vertical menu of text buttons (one per UIDataSource of a UIDataSourceContainer) with nested sub menus.
#ifndef SWG_CLIENT_UIMENU_UIPOPUPMENU_H
#define SWG_CLIENT_UIMENU_UIPOPUPMENU_H

#include "UIEventCallback.h"
#include "UINotification.h"
#include "UIPage.h"

#include <string>

class UIButton;
class UIDataSource;
class UIDataSourceContainer;
class UIPopupMenuStyle;

class UIPopupMenu : public UIPage, public UIEventCallback, public UINotification
{
public:
    static const char *const TypeName;   // "PopupMenu"

    struct PropertyName
    {
        static const UILowerString DataSource;
        static const UILowerString Style;
    };

    struct DataProperties
    {
        static const UILowerString Text;
        static const UILowerString LocalText;
        static const UILowerString SubMenu;
        static const UILowerString Opacity;
        static const UILowerString IsLabel;
    };

    UIPopupMenu();
    explicit UIPopupMenu(UIPage *owningPage);

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual void Link();
    virtual bool ProcessMessage(const UIMessage &);
    virtual UIStyle *GetStyle() const;

    // UIEventCallback
    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);
    virtual void OnHoverIn(UIWidget *context);
    virtual void OnHoverOut(UIWidget *context);
    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnPopupMenuSelection(UIWidget *context);
    // UINotification
    virtual void Notify(UINotificationServer *, UIBaseObject *, UINotification::Code);

    void SetStyle(UIPopupMenuStyle *);
    UIPopupMenuStyle *GetPopupMenuStyle() const { return mStyle; }
    void SetDataSourceContainer(UIDataSourceContainer *);
    UIDataSourceContainer *GetDataSourceContainer() const { return mDataSourceContainer; }
    long GetItemCount() const;
    UIDataSource *AddItem(const std::string &name, const UIString &localLabel);
    UIDataSource *AddItem(const std::string &name, const std::string &globalLabel);
    void ClearItems();
    const std::string &GetSelectedName() const { return mSelectedName; }
    long GetSelectedIndex() const { return mSelectedIndex; }
    const UIDataSource *GetSelectedData() const;
    long GetMinimumDesiredWidth() const { return mMinimumDesiredWidth; }
    void SetMinimumDesiredWidth(long width);
    void SetPopupLocation(const UIPoint &location);
    const UIPoint &GetPopupLocation() const { return mPopupLocation; }
    void SetPopupButtonBehavior(bool b) { mPopupButtonBehavior = b; }
    const UIPoint &GetOffset() const { return mOffset; }
    void SetOffsetIndex(int offsetIndex);
    UIPage *GetOwningPage() const { return mOwningPage; }
    UIButton *GetHoverButton() const { return mHoverButton; }
    void RecreateButtons();

    // the page above `widget` the original uses as the owning page of a sub menu (see the .cpp: it tests the widget itself, not its ancestors)
    static UIBaseObject *findRootPage(const UIBaseObject *widget);

    // Creates a new menu owned by findRootPage(widget) and styled with the PopupStyle of the widget or of
    // its nearest parent widget that has one (UIWidget::FindPopupStyle); null, and nothing allocated, when no widget on the way names one.
    static UIPopupMenu *CreatePopupMenu(UIWidget &widget);

protected:
    virtual ~UIPopupMenu();

private:
    UIPopupMenu(const UIPopupMenu &);
    UIPopupMenu &operator=(const UIPopupMenu &);
    void LayoutButtons();
    long GetButtonIndex(const UIButton *button) const;
    void SetSubMenu(UIPopupMenu *popup, UIButton *button);
    void SetHoverButton(UIButton *button);
    void spawnSubMenu(UIButton &button);

    UIPage *const mOwningPage;
    UIPopupMenuStyle *mStyle;
    UIDataSourceContainer *mDataSourceContainer;
    std::string mSelectedName;
    long mMinimumDesiredWidth;
    long mSelectedIndex;
    UIPoint mPopupLocation;
    UIPopupMenu *mSubMenu;
    UIButton *mSubMenuButton;
    UIButton *mHoverButton;
    long mHoverCountDown;
    bool mPopupButtonBehavior;
    UIPoint mOffset;
    bool mButtonWasPressed;
};

#endif
