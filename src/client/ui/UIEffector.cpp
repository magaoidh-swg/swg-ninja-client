// UIEffector.cpp -- see UIEffector.h.
#include "UIEffector.h"

#include "UIManager.h"

const UILowerString UIEffector::PropertyName::SoundOnActivate("SoundOnActivate");
const UILowerString UIEffector::PropertyName::SoundOnDeactivate("SoundOnDeactivate");
const UILowerString UIEffector::PropertyName::SoundOnDelayActivate("SoundOnDelayActivate");

UIEffector::UIEffector() {}

// the three strings are released, then the UIBaseObject destructor cancels the effector's entries in the manager
UIEffector::~UIEffector() {}

bool UIEffector::IsA(const UITypeID type) const { return type == TUIEffector || UIBaseObject::IsA(type); }

UIEffector::EffectResult UIEffector::OnCreate(UIBaseObject *) { return Continue; }
void UIEffector::OnDestroy(UIBaseObject *) {}

// UIBaseObject's names (sorted) first, then the three sound names
void UIEffector::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    UIBaseObject::GetPropertyNames(in, forCopy);
    in.push_back(PropertyName::SoundOnActivate);
    in.push_back(PropertyName::SoundOnDelayActivate);
    in.push_back(PropertyName::SoundOnDeactivate);
}

bool UIEffector::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PropertyName::SoundOnActivate)
    {
        mSoundOnActivate = value;
        return true;
    }
    if (name == PropertyName::SoundOnDeactivate)
    {
        mSoundOnDeactivate = value;
        return true;
    }
    if (name == PropertyName::SoundOnDelayActivate)
    {
        mSoundOnDelayActivate = value;
        return true;
    }
    return UIBaseObject::SetProperty(name, value);
}

bool UIEffector::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::SoundOnActivate)
    {
        value = mSoundOnActivate;
        return true;
    }
    if (name == PropertyName::SoundOnDeactivate)
    {
        value = mSoundOnDeactivate;
        return true;
    }
    if (name == PropertyName::SoundOnDelayActivate)
    {
        value = mSoundOnDelayActivate;
        return true;
    }
    return UIBaseObject::GetProperty(name, value);
}

// an empty name plays nothing, otherwise the UIManager's sound canvas is asked
void UIEffector::PlaySoundActivate() const
{
    if (!mSoundOnActivate.empty())
        UIManager::gUIManager().PlaySound(UIUnicode::wideToNarrow(mSoundOnActivate).c_str());
}

void UIEffector::PlaySoundDeactivate() const
{
    if (!mSoundOnDeactivate.empty())
        UIManager::gUIManager().PlaySound(UIUnicode::wideToNarrow(mSoundOnDeactivate).c_str());
}

void UIEffector::PlaySoundDelay() const
{
    if (!mSoundOnDelayActivate.empty())
        UIManager::gUIManager().PlaySound(UIUnicode::wideToNarrow(mSoundOnDelayActivate).c_str());
}
