// UIRadialMenu.h -- the radial (pie) menu: up to eight buttons placed on a circle around the pointer, each of which can open a popup sub menu.
#ifndef SWG_CLIENT_UIMENU_UIRADIALMENU_H
#define SWG_CLIENT_UIMENU_UIRADIALMENU_H

#include "UIEventCallback.h"
#include "UINotification.h"
#include "UIPage.h"

#include <string>

class UIButton;
class UIData;
class UIDataSource;
class UIDataSourceContainer;
class UINamespace;
class UIPopupMenu;
class UIRadialMenuStyle;

class UIRadialMenu : public UIPage, public UIEventCallback, public UINotification
{
public:
    static const char *const TypeName;   // "RadialMenu"

    struct PropertyName
    {
        static const UILowerString DataSource;
        static const UILowerString Style;
        static const UILowerString PopupDataNamespace;
        static const UILowerString RadialCenterPrototype;
        static const UILowerString RadialCenterMargin;
    };

    struct DataPropertyName
    {
        static const UILowerString Text;
        static const UILowerString Icon;
    };

    UIRadialMenu();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual void Link();
    virtual bool ProcessMessage(const UIMessage &);
    virtual void Render(UICanvas &) const;
    virtual UIStyle *GetStyle() const;

    // UIEventCallback
    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);
    virtual void OnShow(UIWidget *context);
    virtual void OnHide(UIWidget *context);
    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnPopupMenuSelection(UIWidget *context);
    // UINotification
    virtual void Notify(UINotificationServer *, UIBaseObject *, UINotification::Code);

    void SetStyle(UIRadialMenuStyle *);
    UIRadialMenuStyle *GetRadialMenuStyle() const { return mStyle; }
    void SetDataSource(UIDataSource *);
    UIDataSource *GetDataSource() const { return mDataSource; }
    long GetItemCount() const;
    bool AddItem(const std::string &name, const std::string &globalText, bool enabled, float opacity);   // adds a UIData to the (default) data source
    void ClearItems();
    const std::string &GetSelectedName() const { return mSelectedName; }

    void RecreateButtons();
    void LayoutButtons();
    const UIButton *GetRadialButton(int index) const;
    void SetPopupMenu(UIPopupMenu *);
    UIPopupMenu *GetPopupMenu() const { return mPopupMenu; }
    void SpawnPopupMenu(int index);
    void PlacePopup(int index, UIPopupMenu *popup);
    UIDataSourceContainer *GetPopupDataSourceContainer(int index, bool create = false);
    UIDataSourceContainer *GetPopupDataSourceContainer(const std::string &name, bool create = false);
    void SetPopupDataNamespace(UINamespace *);
    UINamespace *GetPopupDataNamespace() const { return mPopupDataNamespace; }
    void SetRadialCenterPrototype(UIWidget *);
    UIWidget *GetRadialCenterWidget() const { return mRadialCenterWidget; }
    const UIRect &GetRadialCenterMargin() const { return mRadialCenterMargin; }
    long GetHoverButtonIndex() const { return mHoverButtonIndex; }

    // the named item of a popup data source container, created (text, enabled, opacity) when it does not exist yet
    static UIDataSource *AddPopupDataSourceItem(UIDataSourceContainer *container, const std::string &name, const std::string &globalLabel, bool enabled, float opacity);
    static UIDataSource *AddPopupDataSourceItem(UIDataSourceContainer *container, const std::string &name, const UIString &localLabel, bool enabled, float opacity);

protected:
    virtual ~UIRadialMenu();

private:
    UIRadialMenu(const UIRadialMenu &);
    UIRadialMenu &operator=(const UIRadialMenu &);

    UIRadialMenuStyle *mStyle;
    UIDataSource *mDataSource;
    std::string mSelectedName;
    long mHoverButtonIndex;
    unsigned long mHoverButtonTime;
    unsigned long mLastNotifyTime;
    unsigned long mPopupMenuVanishTime;
    long mPopupButtonIndex;
    UIPopupMenu *mPopupMenu;
    UINamespace *mPopupDataNamespace;
    bool mRecursionGuard;
    UIWidget *mRadialCenterWidget;
    UIRect mRadialCenterMargin;
};

#endif
