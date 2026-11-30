// UIFontCharacter.cpp -- see UIFontCharacter.h.
#include "UIFontCharacter.h"

#include "UICanvas.h"
#include "UIManager.h"
#include "UIUtils.h"

const char *const UIFontCharacter::TypeName = "FontCharacter";
const UILowerString UIFontCharacter::PropertyName::Code("Code");
const UILowerString UIFontCharacter::PropertyName::Advance("Advance");
const UILowerString UIFontCharacter::PropertyName::AdvancePre("AdvancePre");
const UILowerString UIFontCharacter::PropertyName::SourceFile("SourceFile");
const UILowerString UIFontCharacter::PropertyName::SourceRect("SourceRect");

UIFontCharacter::UIFontCharacter() : mSourceCanvas(nullptr), mSourcePoint(0, 0), mSize(0, 0), mAdvance(0), mAdvancePre(0), mIndex(0) {}

UIFontCharacter::~UIFontCharacter() { SetSourceCanvas(nullptr); }

bool UIFontCharacter::IsA(const UITypeID type) const { return type == TUIFontCharacter || type == TUIObject; }
const char *UIFontCharacter::GetTypeName() const { return TypeName; }
UIBaseObject *UIFontCharacter::Clone() const { return new UIFontCharacter; }

void UIFontCharacter::SetSourceCanvas(UICanvas *canvas)
{
    if (canvas)
        canvas->Attach(this);
    if (mSourceCanvas)
        mSourceCanvas->Detach(this);
    mSourceCanvas = canvas;
}

void UIFontCharacter::GetLinkPropertyNames(UIPropertyNameVector &in) const
{
    in.push_back(PropertyName::SourceFile);
    UIBaseObject::GetLinkPropertyNames(in);
}

void UIFontCharacter::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    in.push_back(PropertyName::Code);
    in.push_back(PropertyName::Advance);
    in.push_back(PropertyName::AdvancePre);
    in.push_back(PropertyName::SourceFile);
    in.push_back(PropertyName::SourceRect);
    UIBaseObject::GetPropertyNames(in, forCopy);
}

bool UIFontCharacter::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PropertyName::Code)
    {
        long code = 0;
        if (!UIUtils::ParseLong(value, code))
            return false;
        mIndex = static_cast<unsigned short>(code);
        return true;
    }
    if (name == PropertyName::Advance)
    {
        long v = mAdvance;
        const bool ok = UIUtils::ParseLong(value, v);
        mAdvance = v;
        return ok;
    }
    if (name == PropertyName::AdvancePre)
    {
        long v = mAdvancePre;
        const bool ok = UIUtils::ParseLong(value, v);
        mAdvancePre = v;
        return ok;
    }
    if (name == PropertyName::SourceFile)
    {
        UICanvas *canvas = UIManager::gUIManager().GetCanvas(value);
        if (!canvas)
            return false;
        SetSourceCanvas(canvas);
        return true;
    }
    if (name == PropertyName::SourceRect)
    {
        UIRect rect;
        if (!UIUtils::ParseRect(value, rect))
            return false;
        SetSourcePoint(UIPoint(rect.left, rect.top));
        SetSize(UISize(rect.right - rect.left, rect.bottom - rect.top));
        return true;
    }
    return UIBaseObject::SetProperty(name, value);
}

bool UIFontCharacter::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::Code)
        return UIUtils::FormatLong(value, mIndex);
    if (name == PropertyName::Advance)
        return UIUtils::FormatLong(value, mAdvance);
    if (name == PropertyName::AdvancePre)
        return UIUtils::FormatLong(value, mAdvancePre);
    if (name == PropertyName::SourceFile)
    {
        GetPathTo(value, mSourceCanvas);
        return true;
    }
    if (name == PropertyName::SourceRect)
        return UIUtils::FormatRect(value, UIRect(mSourcePoint.x, mSourcePoint.y, mSourcePoint.x + mSize.x, mSourcePoint.y + mSize.y));
    return UIBaseObject::GetProperty(name, value);
}
