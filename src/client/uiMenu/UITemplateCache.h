// UITemplateCache.h -- the per-data-row widget instances a template-driven widget (list box, drop-down box, tooltip style) has made: data row -> the top-level
// widgets instantiated from the template for it.
#ifndef SWG_CLIENT_UIMENU_UITEMPLATECACHE_H
#define SWG_CLIENT_UIMENU_UITEMPLATECACHE_H

#include "UIEventCallback.h"
#include "UINotification.h"
#include "UITypes.h"

#include <vector>

class UIBaseObject;
class UIData;
class UITemplate;
class UIWidget;

class UITemplateCache : public UINotification, public UIEventCallback
{
public:
    typedef std::vector<UIWidget *> WidgetVector;
    typedef std::vector<UIWidget *> UIWidgetVector;

    UITemplateCache();
    virtual ~UITemplateCache();

    virtual void Notify(UINotificationServer *notifyingObject, UIBaseObject *contextObject, UINotification::Code code);
    virtual void OnWidgetDataChanged(const UIWidget *context, const UINarrowString &property, const UIString &value);

    WidgetVector *Get(const UIData *data) const;
    void Add(UIData *data, WidgetVector *instance);
    void Add(UIData *data, UITemplate *templateToInstanciate, UIBaseObject *parent);
    void Remove(UIData *data);
    void Clear();
    bool empty() const;

private:
    UITemplateCache(const UITemplateCache &);
    UITemplateCache &operator=(const UITemplateCache &);

    struct DataToTemplateInstanceMap;
    DataToTemplateInstanceMap *mCache;
    UIData *mModifyingData;
};

#endif
