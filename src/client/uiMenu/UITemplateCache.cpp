// UITemplateCache.cpp -- see UITemplateCache.h.
#include "UITemplateCache.h"

#include "UIData.h"
#include "UILoader.h"
#include "UITemplate.h"
#include "UIWidget.h"

#include <cstring>
#include <map>

#ifdef _MSC_VER
#define SWG_STRNICMP _strnicmp
#else
#include <strings.h>
#define SWG_STRNICMP strncasecmp
#endif

struct UITemplateCache::DataToTemplateInstanceMap
{
    typedef std::map<UIData *, WidgetVector *> Container;
    Container c;
};

UITemplateCache::UITemplateCache() : UINotification(), UIEventCallback(), mCache(new DataToTemplateInstanceMap), mModifyingData(nullptr) {}

UITemplateCache::~UITemplateCache()
{
    Clear();
    mModifyingData = nullptr;
    delete mCache;
    mCache = nullptr;
}

// a data row that changes (anything but the change this cache is making itself through OnWidgetDataChanged) drops its instances
void UITemplateCache::Notify(UINotificationServer *, UIBaseObject *contextObject, UINotification::Code)
{
    if (contextObject && contextObject->IsA(TUIData))
    {
        if (contextObject != mModifyingData)
            Remove(static_cast<UIData *>(contextObject));
    }
}

UITemplateCache::WidgetVector *UITemplateCache::Get(const UIData *data) const
{
    DataToTemplateInstanceMap::Container::const_iterator i = mCache->c.find(const_cast<UIData *>(data));
    return i != mCache->c.end() ? i->second : nullptr;
}

// takes the instance vector over (and a reference to the data row, which it listens to)
void UITemplateCache::Add(UIData *data, WidgetVector *instance)
{
    Remove(data);
    data->Listen(this);
    data->Attach(nullptr);
    mCache->c[data] = instance;
}

// instantiates the template for the row; the properties "<widget name>.<property>" of the row are applied to the matching widget
void UITemplateCache::Add(UIData *data, UITemplate *templateToInstanciate, UIBaseObject *parent)
{
    UILoader loader;
    WidgetVector *instance = new WidgetVector;

    templateToInstanciate->Instanciate(loader, *static_cast<UIBaseObject *>(data), instance);

    for (WidgetVector::iterator i = instance->begin(); i != instance->end(); ++i)
    {
        UIWidget *const widget = *i;
        widget->SetParent(parent);
        widget->Link();
        widget->AddCallback(this);

        const UINarrowString prefix(widget->GetName() + ".");
        const size_t prefixLength = prefix.length();
        const UIBaseObject::UIPropertyNameMap *const props = data->GetPropertyMap();
        if (props)
        {
            for (UIBaseObject::UIPropertyNameMap::const_iterator it = props->begin(); it != props->end(); ++it)
            {
                const UILowerString &name = it->first;
                if (SWG_STRNICMP(prefix.c_str(), name.c_str(), prefixLength) == 0 && name.c_str()[prefixLength] != 0)
                    widget->SetProperty(UILowerString(name.c_str() + prefixLength), it->second);
            }
        }
    }
    Add(data, instance);
}

void UITemplateCache::Remove(UIData *data)
{
    DataToTemplateInstanceMap::Container::iterator i = mCache->c.find(data);
    if (i == mCache->c.end())
        return;

    WidgetVector *const instance = i->second;
    data->StopListening(this);
    for (WidgetVector::iterator w = instance->begin(); w != instance->end(); ++w)
    {
        (*w)->RemoveCallback(this);
        (*w)->Detach(nullptr);
    }
    delete instance;
    mCache->c.erase(i);
    data->Detach(nullptr);
}

void UITemplateCache::Clear()
{
    while (!mCache->c.empty())
    {
        DataToTemplateInstanceMap::Container::iterator i = mCache->c.begin();
        WidgetVector *const instance = i->second;
        UIData *const data = i->first;
        data->StopListening(this);
        data->Detach(nullptr);
        for (WidgetVector::iterator w = instance->begin(); w != instance->end(); ++w)
        {
            (*w)->RemoveCallback(this);
            (*w)->Detach(nullptr);
        }
        delete instance;
        mCache->c.erase(mCache->c.begin());
    }
}

bool UITemplateCache::empty() const { return mCache->c.empty(); }

// a widget of an instance reports a changed property: the row it was made for receives "<widget name>.<property>"
void UITemplateCache::OnWidgetDataChanged(const UIWidget *context, const UINarrowString &property, const UIString &value)
{
    if (context->GetName().empty())
        return;

    UIData *dataResult = nullptr;
    for (DataToTemplateInstanceMap::Container::iterator mit = mCache->c.begin(); dataResult == nullptr && mit != mCache->c.end(); ++mit)
    {
        const WidgetVector *const instance = mit->second;
        for (WidgetVector::const_iterator it = instance->begin(); it != instance->end(); ++it)
        {
            if (*it == context)
            {
                dataResult = mit->first;
                break;
            }
        }
    }

    if (dataResult)
    {
        const UINarrowString name(context->GetName() + "." + property);
        mModifyingData = dataResult;
        dataResult->SetProperty(UILowerString(name), value);
        mModifyingData = nullptr;
    }
}
