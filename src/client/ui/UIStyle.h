// UIStyle.h -- base class of the reference-counted style objects (image / text / rectangle / ... styles).
#ifndef SWG_CLIENT_UI_UISTYLE_H
#define SWG_CLIENT_UI_UISTYLE_H

#include "UIBaseObject.h"

class UIStyle : public UIBaseObject
{
public:
    static const char *const TypeName;   // "Style"

    UIStyle() {}
    virtual bool IsA(const UITypeID type) const { return type == TUIStyle || UIBaseObject::IsA(type); }
    virtual const char *GetTypeName() const { return TypeName; }

protected:
    UIStyle(const UIStyle &rhs) : UIBaseObject(rhs) {}                      // copies name and properties; the derived styles' Clone paths use it
    virtual ~UIStyle() {}
private:
    UIStyle &operator=(const UIStyle &);
};

#endif
