// UITemplate.h -- a stored fragment of UI markup ("<Button Name='$Name$' .../>") that is instantiated once per data row: the "$property$" placeholders of every
// token are replaced by the properties of the UIData the instance is made for.
#ifndef SWG_CLIENT_UIMENU_UITEMPLATE_H
#define SWG_CLIENT_UIMENU_UITEMPLATE_H

#include "UIBaseObject.h"
#include "UILoaderToken.h"
#include "UINotification.h"

#include <list>
#include <vector>

class UILoader;
class UIWidget;

class UITemplate : public UIBaseObject, public UINotificationServer
{
public:
    typedef std::list<UILoaderToken> UILoaderTokenList;
    typedef std::vector<UIWidget *> UIWidgetVector;

    static char TokenDelimitor;
    static const char *const TypeName;   // "Template"

    struct PropertyName
    {
        static const UILowerString Size, Template;
    };

    UITemplate();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;

    void AddToken(const UILoaderToken &);
    void GetTokens(UILoaderTokenList &out) const;

    void SetSize(const UISize &size) { mSize = size; }
    void GetSize(UISize &out) const { out = mSize; }
    UISize GetSize() const { return mSize; }
    UIScalar GetWidth() const { return mSize.x; }
    UIScalar GetHeight() const { return mSize.y; }

    void GetTemplate(UIString &out) const;
    void SetTemplate(const UIString &newTemplate);

    // loads every token (placeholders filled from `valueSource`) through `loader`; the loaded widgets are appended to `topLevelObjects`
    // (referenced), any other object is released again
    void Instanciate(UILoader &loader, const UIBaseObject &valueSource, UIWidgetVector *topLevelObjects = nullptr) const;

protected:
    virtual ~UITemplate();

private:
    UITemplate(const UITemplate &);
    UITemplate &operator=(const UITemplate &);

    void FillOutTemplate(const UIBaseObject &valueSource, const UIString &in, UIString &out) const;

    UISize mSize;
    UILoaderTokenList mTemplateTokens;
};

#endif
