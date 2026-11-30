// UIDeformer.cpp -- see UIDeformer.h.
#include "UIDeformer.h"

#include "UIWidget.h"

const char *const UIDeformer::TypeName = "Deformer";

UIDeformer::UIDeformer() : mTarget(nullptr), mOriginalSize(0, 0) {}

// the original clears the pointer of every UIWatcher<UIDeformer> that watches the deformer (the target widget's +f8 member)
UIDeformer::~UIDeformer()
{
    if (mTarget && mTarget->GetDeformer() == this)
        mTarget->SetDeformer(nullptr);
    mTarget = nullptr;
}

// TUIDeformer (0x44), else UIEffector::IsA
bool UIDeformer::IsA(const UITypeID type) const { return type == TUIDeformer || UIEffector::IsA(type); }

const char *UIDeformer::GetTypeName() const { return TypeName; }

void UIDeformer::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const { UIEffector::GetPropertyNames(in, forCopy); }
bool UIDeformer::SetProperty(const UILowerString &name, const UIString &value) { return UIEffector::SetProperty(name, value); }
bool UIDeformer::GetProperty(const UILowerString &name, UIString &value) const { return UIEffector::GetProperty(name, value); }

// a widget becomes the target (virtual SetTarget, slot 33); the effector is never stopped here
UIEffector::EffectResult UIDeformer::OnCreate(UIBaseObject *theObject)
{
    if (theObject->IsA(TUIWidget))
        SetTarget(static_cast<UIWidget *>(theObject));
    return Continue;
}

UIEffector::EffectResult UIDeformer::Effect(UIBaseObject *) { return Continue; }

// the target changes -> OnTargetChanged(new, old) (slot 36), then the activate / deactivate sound
void UIDeformer::SetTarget(UIWidget *newTarget)
{
    if (GetTarget() == newTarget)
        return;
    UIWidget *const oldTarget = mTarget;
    mTarget = newTarget;
    OnTargetChanged(newTarget, oldTarget);
    if (newTarget)
        PlaySoundActivate();
    else
        PlaySoundDeactivate();
}

// the old target gets its size back (only when it is still the target), is detached and loses its deformer; the new target is
// attached, its size remembered and the deformer set on it
void UIDeformer::OnTargetChanged(UIWidget *newTarget, UIWidget *oldTarget)
{
    if (oldTarget && oldTarget->IsA(TUIWidget))
    {
        if (oldTarget == mTarget)
            oldTarget->SetSize(mOriginalSize);
        oldTarget->Detach(nullptr);
        oldTarget->SetDeformer(nullptr);
    }
    if (newTarget && newTarget->IsA(TUIWidget))
    {
        newTarget->Attach(nullptr);
        mOriginalSize = newTarget->GetSize();
        newTarget->SetDeformer(this);
    }
}

UIWidget *UIDeformer::GetTarget() const { return mTarget; }

void UIDeformer::Notify(UINotificationServer *, UIBaseObject *, UINotification::Code) {}

// SetTarget(0), then the base Detach with a null owner
bool UIDeformer::Detach(const UIBaseObject *)
{
    SetTarget(nullptr);
    return UIEffector::Detach(nullptr);
}

UIFloatPoint UIDeformer::GetDeformedScale() const { return UIFloatPoint::one; }
