// UIDeformerHUD.h -- bends the target downwards towards its left and right edges (a curved "heads up display" look): y += sqrt(xoffset^2 + shift) * scale.
#ifndef SWG_CLIENT_UI_UIDEFORMERHUD_H
#define SWG_CLIENT_UI_UIDEFORMERHUD_H

#include "UIDeformer.h"

class UIDeformerHUD : public UIDeformer
{
public:
    static const char *const TypeName;   // "DeformerHUD"

    struct PropertyName
    {
        static const UILowerString WarpScale;
        static const UILowerString WarpShift;
    };

    UIDeformerHUD();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual bool Deform(UICanvas &canvas, const UIFloatPoint *points, UIFloatPoint *out, size_t count);

    float GetWarpScale() const { return mWarpScale; }
    float GetWarpShift() const { return mWarpShift; }

protected:
    virtual ~UIDeformerHUD();

private:
    UIDeformerHUD(const UIDeformerHUD &);
    UIDeformerHUD &operator=(const UIDeformerHUD &);

    float mWarpScale;   // +60
    float mWarpShift;   // +64
};

#endif
