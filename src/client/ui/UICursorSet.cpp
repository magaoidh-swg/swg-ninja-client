// UICursorSet.cpp -- see UICursorSet.h.
#include "UICursorSet.h"

#include "UICursor.h"
#include "UIUtils.h"

#include <cstdlib>

const char *const UICursorSet::TypeName = "CursorSet";
const UILowerString UICursorSet::PropertyName::Count("Count");

UICursorSet::UICursorSet() : mCursors(nullptr), mCount(0) {}

UICursorSet::~UICursorSet()
{
    for (int i = 0; i < mCount; ++i)
        if (mCursors[i])
            mCursors[i]->Detach(this);
    std::free(mCursors);
    mCursors = nullptr;
}

bool UICursorSet::IsA(const UITypeID type) const { return type == TUICursorSet || type == TUIObject; }
const char *UICursorSet::GetTypeName() const { return TypeName; }
UIBaseObject *UICursorSet::Clone() const { return new UICursorSet; }

UICursor *UICursorSet::GetCursor(int index) const
{
    if (index >= 0 && index < mCount)
        return mCursors[index];
    return nullptr;
}

// the new cursor is attached before the old one is released
void UICursorSet::SetCursor(int index, UICursor *cursor)
{
    if (index >= 0 && index < mCount)
    {
        if (cursor)
            cursor->Attach(this);
        if (mCursors[index])
            mCursors[index]->Detach(this);
        mCursors[index] = cursor;
    }
}

// A count below one just zeroes the count (the cursors it held are not detached, as in the original).
void UICursorSet::SetCount(int count)
{
    if (mCount == count || count < 0)
        return;
    UICursor **newCursors = nullptr;
    if (count < 1)
    {
        mCount = 0;
    }
    else
    {
        newCursors = static_cast<UICursor **>(std::malloc(static_cast<size_t>(count) * sizeof(UICursor *)));
        for (int i = 0; i < count; ++i)
            newCursors[i] = nullptr;
        const int keep = count < mCount ? count : mCount;
        for (int i = 0; i < keep; ++i)
        {
            newCursors[i] = mCursors[i];
            if (newCursors[i])
                newCursors[i]->Attach(this);
        }
        for (int i = 0; i < mCount; ++i)
            if (mCursors[i])
                mCursors[i]->Detach(this);
        mCount = count;
    }
    std::free(mCursors);
    mCursors = newCursors;
}

// "Count", then the base class names (the numbered cursors live in the property map)
void UICursorSet::GetLinkPropertyNames(UIPropertyNameVector &in) const
{
    in.push_back(PropertyName::Count);
    UIBaseObject::GetPropertyNames(in, false);
}

void UICursorSet::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    in.push_back(PropertyName::Count);
    UIBaseObject::GetPropertyNames(in, forCopy);
}

// A property whose name starts with a digit selects cursor number atol(name) (CRT isdigit / atol on the first characters).
bool UICursorSet::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PropertyName::Count)
    {
        long count = 0;
        if (!UIUtils::ParseLong(value, count))
            return false;
        if (count < 0)
            return false;
        SetCount(static_cast<int>(count));
        return true;
    }
    const UINarrowString &text = name.get();
    if (!text.empty() && UICType::isDigit(static_cast<unsigned char>(text[0])))
    {
        const int index = UIUtils::CrtAtoi(text.c_str());
        if (index >= 0 && index < mCount)
        {
            UIBaseObject *cursor = GetObjectFromPath(value, TUICursor);
            if (cursor || value.empty())
                SetCursor(index, static_cast<UICursor *>(cursor));
        }
    }
    return UIBaseObject::SetProperty(name, value);
}

bool UICursorSet::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::Count)
        return UIUtils::FormatLong(value, mCount);
    const UINarrowString &text = name.get();
    if (!text.empty() && UICType::isDigit(static_cast<unsigned char>(text[0])))
    {
        UICursor *cursor = GetCursor(UIUtils::CrtAtoi(text.c_str()));
        if (cursor)
        {
            GetPathTo(value, cursor);
            return true;
        }
    }
    return UIBaseObject::GetProperty(name, value);
}

void UICursorSet::Link()
{
    UIBaseObject::Link();
    for (int i = 0; i < mCount; ++i)
        if (mCursors[i])
            mCursors[i]->Link();
}
