// UIDeformer.h -- base class of the vertex deformers: UIEffector objects that a widget carries (UIWidget +f8) and whose Deform() warps every vertex the
// widget draws while it is queued on the canvas (UICanvas::QueueDeformer / Deform / GetDeformScale).
#ifndef SWG_CLIENT_UI_UIDEFORMER_H
#define SWG_CLIENT_UI_UIDEFORMER_H

#include "UIEffector.h"
#include "UINotification.h"

#include <cstddef>

class UICanvas;
class UIWidget;

// the watched-object mix-in (a vtable holding the destructor only)
class UIWatchable
{
public:
    UIWatchable() {}
    virtual ~UIWatchable() {}
};

class UIDeformer : public UIEffector, public UINotification, public UIWatchable
{
public:
    static const char *const TypeName;   // "Deformer"

    UIDeformer();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual EffectResult Effect(UIBaseObject *theObject);                                              // Continue
    virtual EffectResult OnCreate(UIBaseObject *theObject);
    virtual bool Detach(const UIBaseObject *);

    // slot 32: true when `out` was written (the next deformer then reads from `out`)
    virtual bool Deform(UICanvas &canvas, const UIFloatPoint *points, UIFloatPoint *out, size_t count) = 0;
    virtual void SetTarget(UIWidget *target);
    virtual UIWidget *GetTarget() const;
    virtual UIFloatPoint GetDeformedScale() const;
    virtual void Notify(UINotificationServer *, UIBaseObject *, UINotification::Code);                 // nothing

    const UISize &GetOriginalSize() const { return mOriginalSize; }

protected:
    virtual void OnTargetChanged(UIWidget *newTarget, UIWidget *oldTarget);
    virtual ~UIDeformer();

private:
    UIDeformer(const UIDeformer &);
    UIDeformer &operator=(const UIDeformer &);

    UIWidget *mTarget;       // +54
    UISize mOriginalSize;    // +58
};

#endif
