// UIGrid.h -- the data-driven cell grid: a UIGridStyle draws the cell background / grid lines, and every record of a data source places a template instance on
// a rectangle of cells ("L" = the cell location, "E" = the extent in cells, "T" = the path of the UITemplate to instantiate for it).
#ifndef SWG_CLIENT_UIMENU_UIGRID_H
#define SWG_CLIENT_UIMENU_UIGRID_H

#include "UINotification.h"
#include "UITemplateCache.h"
#include "UIWidget.h"

#include <set>

class UIData;
class UIDataSource;
class UIGridStyle;
class UITemplate;

class UIGrid : public UIWidget, public UINotification
{
public:
    typedef std::set<UITemplate *> UITemplateSet;

    static const char *const TypeName;   // "Grid"

    struct PropertyName
    {
        static const UILowerString CellCount;
        static const UILowerString CellSize;
        static const UILowerString DataSource;
        static const UILowerString SelectedItem;
        static const UILowerString Style;
    };

    UIGrid();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void Notify(UINotificationServer *notifyingObject, UIBaseObject *contextObject, UINotification::Code code);
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual void Render(UICanvas &) const;
    virtual UIWidget *GetWidgetFromPoint(const UIPoint &, bool mustGetInput) const;
    virtual UIStyle *GetStyle() const;

    void SetStyle(UIGridStyle *);
    UIGridStyle *GetGridStyle() const { return mStyle; }
    void SetDataSource(UIDataSource *);
    UIDataSource *GetDataSource() const { return mDataSource; }
    UIData *GetSelectedDataObject() const { return mSelectedDataObject; }
    const UISize &GetCellCount() const { return mCellCount; }
    const UISize &GetCellSize() const { return mCellSize; }
    const bool *GetCellSelectedState() const { return mCellSelectedState; }
    const UITemplateSet &GetAttachedTemplates() const { return mAttachedTemplates; }
    const UITemplateCache &GetTemplateCache() const { return mTemplateCache; }

protected:
    virtual ~UIGrid();

private:
    UIGrid(const UIGrid &);
    UIGrid &operator=(const UIGrid &);

    // moves every widget of the instance by the cell's offset
    void TranslateTemplateInstanceToCell(UITemplateCache::WidgetVector *instance, const UIPoint &cellLocation) const;

    UIGridStyle *mStyle;
    UIData *mSelectedDataObject;
    UIDataSource *mDataSource;
    UISize mCellCount;
    UISize mCellSize;
    bool *mCellSelectedState;
    UITemplateSet mAttachedTemplates;
    UITemplateCache mTemplateCache;
};

#endif
