// UIPalette.cpp -- see UIPalette.h.
#include "UIPalette.h"

#include "UIManager.h"
#include "UIOutputStream.h"
#include "UIPage.h"
#include "UIUtils.h"

#include <cstring>
#include <vector>

const char *const UIPalette::TypeName = "Palette";   // the pointer
const UILowerString UIPalette::PropertyName::Reset("Reset");
const UILowerString UIPalette::PropertyName::AccentDark("AccentDark");
const UILowerString UIPalette::PropertyName::AccentLight("AccentLight");
const UILowerString UIPalette::PropertyName::BaseDark("BaseDark");
const UILowerString UIPalette::PropertyName::BaseLight("BaseLight");
const UILowerString UIPalette::PropertyName::Highlight("Highlight");
const UILowerString UIPalette::PropertyName::TextDark("TextDark");
const UILowerString UIPalette::PropertyName::TextLight("TextLight");
const UILowerString UIPalette::PropertyName::SpaceEnabled("SpaceEnabled");

namespace
{
    typedef std::map<UILowerString, UILowerString> PropertyMap;   // palette property name -> target property name
    typedef std::map<int, PropertyMap> Registry;                  // by type id (ascending, like the original's tree)

    struct Entry { int type; const char *paletteProperty; const char *targetProperty; };

    // the table the UIManager constructor registers: type, palette property, target colour property
    const Entry kDefaults[] = {
        { 0x0b, "PalColor", "Color" }, { 0x0b, "PalBgColor", "BackgroundColor" }, { 0x0b, "PalBgTint", "BackgroundTint" },
        { 0x55, "PalGridH", "GridColorHorizontal" }, { 0x55, "PalGridV", "GridColorVertical" }, { 0x55, "PalText", "DefaultTextColor" },
        { 0x55, "PalSelectionBg", "SelectionColorBackground" }, { 0x55, "PalSelectionRect", "SelectionColorRect" },
        { 0x55, "PalSelectedText", "SelectionTextColor" },
        { 0x0f, "PalText", "TextColor" },
        { 0x28, "PalPie", "PieColor" },
        { 0x23, "PalText", "TextColor" },
        { 0x30, "PalBg", "BackgroundColor" }, { 0x30, "PalText", "DefaultTextColor" }, { 0x30, "PalGrid", "GridColor" },
        { 0x30, "PalSelectionBg", "SelectionColorBackground" }, { 0x30, "PalSelectionRect", "SelectionColorRect" },
        { 0x30, "PalSelectedText", "SelectionTextColor" },
        { 0x2b, "PalDisabledText", "DisabledTextColor" }, { 0x2b, "PalDisabledIcon", "DisabledIconColor" },
        { 0x2b, "PalHoverText", "MouseOverTextColor" }, { 0x2b, "PalHoverIcon", "MouseOverIconColor" },
        { 0x2b, "PalNormalText", "NormalTextColor" }, { 0x2b, "PalNormalIcon", "NormalIconColor" },
        { 0x2b, "PalActivatedText", "PressedTextColor" }, { 0x2b, "PalActivatedIcon", "PressedIconColor" },
        { 0x2b, "PalSelectedText", "SelectedTextColor" }, { 0x2b, "PalSelectedIcon", "SelectedIconColor" },
        { 0x35, "PalColor", "Color" },
        { 0x3d, "PalText", "TextColor" },
        { 0x3f, "PalGrid", "GridColor" }, { 0x3f, "PalSelectionBg", "SelectionColorBackground" }, { 0x3f, "PalSelectionRect", "SelectionColorRect" },
        { 0x3f, "PalText", "DefaultTextColor" }, { 0x3f, "PalTextHighlight", "DefaultTextColorHighlight" },
        { 0x3f, "PalTextLowlight", "DefaultTextColorLowlight" }, { 0x3f, "PalSelectedText", "SelectionTextColor" },
        { 0x3f, "PalSelectedTextHighlight", "SelectionTextColorHighlight" }, { 0x3f, "PalSelectedTextLowlight", "SelectionTextColorLowlight" },
        { 0x43, "PalTarget", "TargetColor" }, { 0x43, "PalTarget2", "TargetColor2" },
        { 0x3c, "PalCarat", "CaratColor" }, { 0x3c, "PalSelection", "SelectionColor" }, { 0x3c, "PalText", "TextColor" }
    };

    Registry &registry()
    {
        static Registry r;
        static bool filled = false;
        if (!filled)
        {
            filled = true;
            for (size_t i = 0; i < sizeof(kDefaults) / sizeof(kDefaults[0]); ++i)
                r[kDefaults[i].type].insert(std::make_pair(UILowerString(kDefaults[i].paletteProperty), UILowerString(kDefaults[i].targetProperty)));
        }
        return r;
    }
}

UIPalette::UIPalette() : mDirty(true), mSpaceEnabled(false) {}

UIPalette::~UIPalette() {}

bool UIPalette::IsA(const UITypeID type) const { return type == TUIPalette || type == TUIObject; }
const char *UIPalette::GetTypeName() const { return TypeName; }
UIBaseObject *UIPalette::Clone() const { return new UIPalette; }

void UIPalette::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    in.push_back(PropertyName::Reset);
    in.push_back(PropertyName::AccentDark);
    in.push_back(PropertyName::AccentLight);
    in.push_back(PropertyName::BaseDark);
    in.push_back(PropertyName::BaseLight);
    in.push_back(PropertyName::Highlight);
    in.push_back(PropertyName::TextDark);
    in.push_back(PropertyName::TextLight);
    in.push_back(PropertyName::SpaceEnabled);
    UIBaseObject::GetPropertyNames(in, forCopy);
}

// every other property is a colour definition: it dirties the table
bool UIPalette::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PropertyName::Reset)
    {
        ApplyToUI();
        return true;
    }
    if (name == PropertyName::SpaceEnabled)
        return UIUtils::ParseBoolean(value, mSpaceEnabled);
    mDirty = true;
    return UIBaseObject::SetProperty(name, value);
}

bool UIPalette::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::SpaceEnabled)
        return UIUtils::FormatBoolean(value, mSpaceEnabled);
    return UIBaseObject::GetProperty(name, value);
}

// every property that is a colour (or the name of an already defined one) becomes an entry. The original's second attempt parses the
// SAME property value again (so it never succeeds where the first one failed); the colour definitions refer to each other only in property order.
void UIPalette::Rebuild() const
{
    mDirty = false;
    mColors.clear();
    const UIPropertyNameMap *properties = GetPropertyMap();
    if (!properties)
        return;
    for (UIPropertyNameMap::const_iterator i = properties->begin(); i != properties->end(); ++i)
    {
        UIColor color(0, 0, 0, 0);
        bool ok = UIUtils::ParseColor(i->second, color);
        if (!ok)
        {
            const UILowerString referent(UIUnicode::wideToNarrow(i->second));
            ok = GetColor(referent, color);
        }
        if (ok)
        {
            mColors[i->first] = color;
            continue;
        }
        const UINarrowString propertyName = i->first.get();
        if (!propertyName.empty() && std::strstr(propertyName.c_str(), "notcolor_") == nullptr)
            *GetUIOutputStream() << "Palette [" << GetName() << "]: Unable to find or parse referent color [" << UIUnicode::wideToNarrow(i->second)
                                 << "] for [" << propertyName << "]\n";
    }
}

bool UIPalette::GetColor(const UILowerString &name, UIColor &out) const
{
    if (mDirty)
        Rebuild();
    const std::map<UILowerString, UIColor>::const_iterator found = mColors.find(name);
    if (found == mColors.end())
        return false;
    out = found->second;
    return true;
}

UIPalette *UIPalette::GetDefaultPalette()
{
    UIPage *root = UIManager::gUIManager().GetRootPage();
    if (!root)
        return nullptr;
    static const UILowerString paletteProperty("palette");
    UINarrowString path;
    if (!root->GetPropertyNarrow(paletteProperty, path))
        return nullptr;
    return static_cast<UIPalette *>(root->GetObjectFromPath(path.c_str(), TUIPalette));
}

void UIPalette::RegisterProperty(UITypeID type, const UILowerString &paletteProperty, const UILowerString &targetProperty)
{
    registry()[static_cast<int>(type)].insert(std::make_pair(paletteProperty, targetProperty));
}

void UIPalette::AppendPropertyNames(UITypeID type, UIPropertyNameVector &out)
{
    Registry &r = registry();
    const Registry::const_iterator found = r.find(static_cast<int>(type));
    if (found == r.end())
        return;
    for (PropertyMap::const_iterator i = found->second.begin(); i != found->second.end(); ++i)
        out.push_back(i->first);
}

bool UIPalette::TrySetProperty(UIBaseObject &object, const UILowerString &name, const UIString &value)
{
    if (value.empty())
        return false;
    UIPalette *palette = GetDefaultPalette();
    if (!palette)
        return false;
    const UILowerString colorName(UIUnicode::wideToNarrow(value));
    Registry &r = registry();
    for (Registry::const_iterator type = r.begin(); type != r.end(); ++type)
    {
        if (!object.IsA(static_cast<UITypeID>(type->first)))
            continue;
        const PropertyMap::const_iterator target = type->second.find(name);
        if (target == type->second.end())
            continue;
        UIColor color(0, 0, 0, 0);
        if (palette->GetColor(colorName, color))
        {
            object.SetPropertyColor(target->second, color);
            return true;
        }
        *GetUIOutputStream() << "Palette [" << palette->GetName() << "]: Unable to find palette color [" << colorName.get() << "] for ["
                             << object.GetFullPath() << "]." << "[" << name.get() << "].\n";
    }
    return false;
}

void UIPalette::CopyPropertiesFrom(UITypeID type, UIBaseObject &to, const UIBaseObject &from)
{
    Registry &r = registry();
    const Registry::const_iterator found = r.find(static_cast<int>(type));
    if (found == r.end())
        return;
    UIString value;
    for (PropertyMap::const_iterator i = found->second.begin(); i != found->second.end(); ++i)
    {
        value.clear();
        from.GetProperty(i->first, value);
        to.SetProperty(i->first, value);
    }
}

void UIPalette::ApplyToObject(UIBaseObject &object)
{
    UIPalette *palette = GetDefaultPalette();
    if (!palette)
        return;
    Registry &r = registry();
    for (Registry::const_iterator type = r.begin(); type != r.end(); ++type)
    {
        if (!object.IsA(static_cast<UITypeID>(type->first)))
            continue;
        for (PropertyMap::const_iterator i = type->second.begin(); i != type->second.end(); ++i)
        {
            UINarrowString colorName;
            if (!object.GetPropertyNarrow(i->first, colorName))
                continue;
            UIColor color(0, 0, 0, 0);
            if (palette->GetColor(UILowerString(colorName), color))
                object.SetPropertyColor(i->second, color);
        }
    }
}

void UIPalette::ApplyToUI()
{
    if (mDirty)
        Rebuild();
    if (this != GetDefaultPalette())
        return;
    UIPage *root = UIManager::gUIManager().GetRootPage();
    if (!root)
        return;
    std::vector<UIBaseObject *> pending;
    pending.push_back(root);
    while (!pending.empty())
    {
        UIBaseObject *object = pending.back();
        pending.pop_back();
        UIObjectList children;
        object->GetChildren(children);
        for (UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
            pending.push_back(*i);
        ApplyToObject(*object);
    }
}
