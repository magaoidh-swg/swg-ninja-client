// UITextStyleManager.cpp -- see UITextStyleManager.h.
#include "UITextStyleManager.h"

#include "UILoader.h"
#include "UINamespace.h"
#include "UIOutputStream.h"
#include "UIPage.h"
#include "UITextStyle.h"
#include "UIUtils.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>

const char *const UITextStyleManager::TypeName = "TextStyleManager";
const UILowerString UITextStyleManager::PropertyName::FontLocale("FontLocale");
const UILowerString UITextStyleManager::PropertyName::FontFaces("FontFaces");
UITextStyleManager *UITextStyleManager::s_instance = nullptr;
UINarrowString UITextStyleManager::s_fontLocale;

static_assert(TUITextStyleManager == 0x5d, "UITextStyleManager::IsA");

namespace
{
    // sharedUnicode tokenize: skips leading delimiters, the token runs to the next delimiter
    bool nextToken(const UIString &text, size_t &position, UIString &token, const char16_t *delimiters)
    {
        const auto isDelimiter = [delimiters](char16_t c) {
            for (const char16_t *d = delimiters; *d; ++d)
                if (*d == c)
                    return true;
            return false;
        };
        size_t start = position;
        while (start < text.size() && isDelimiter(text[start]))
            ++start;
        if (start >= text.size())
            return false;
        size_t end = start;
        while (end < text.size() && !isDelimiter(text[end]))
            ++end;
        token = text.substr(start, end - start);
        position = end;
        return true;
    }
}

UITextStyleManager &UITextStyleManager::GetInstance()
{
    if (!s_instance)
        new UITextStyleManager;   // the constructor publishes the singleton
    return *s_instance;
}

UITextStyleManager::UITextStyleManager() : mLoaded(false) { s_instance = this; }

UITextStyleManager::~UITextStyleManager()
{
    if (s_instance == this)
        s_instance = nullptr;
}

bool UITextStyleManager::IsA(const UITypeID type) const { return type == TUITextStyleManager || type == TUIObject; }
const char *UITextStyleManager::GetTypeName() const { return TypeName; }
UIBaseObject *UITextStyleManager::Clone() const { return nullptr; }

void UITextStyleManager::LoadFonts(UIPage &root, UILoader &loader)
{
    // the locale of the font set: the global when set, else this object's FontLocale property
    UIString locale;
    if (s_fontLocale.empty())
    {
        if (!GetProperty(PropertyName::FontLocale, locale))
            s_fontLocale = "en";   // (the original leaves the local copy empty in this case)
    }
    else
        locale = UIUnicode::narrowToWide(s_fontLocale);

    char buffer[512];
    std::snprintf(buffer, sizeof(buffer), "Fonts_%s", UIUnicode::wideToNarrow(locale).c_str());
    UIString fontList;
    GetProperty(UILowerString(buffer), fontList);

    UINamespace *fonts = new UINamespace;
    fonts->SetName("Fonts");
    root.AddChild(fonts);

    UILoader::UIObjectList loaded;
    static const char16_t kLineBreaks[] = { 0x0d, 0x0a, 0 };
    size_t position = 0;
    UIString token;
    while (nextToken(fontList, position, token, kLineBreaks))
    {
        UINarrowString text = "<include>";
        text += UIUnicode::wideToNarrow(token);
        text += "</include>\n";
        loader.LoadFromString(text, loaded, false);
    }
    for (UILoader::UIObjectList::const_iterator i = loaded.begin(); i != loaded.end(); ++i)
        fonts->AddChild(*i);

    UIString faceList;
    GetProperty(PropertyName::FontFaces, faceList);
    static const char16_t kComma[] = { u',', 0 };
    position = 0;
    while (nextToken(faceList, position, token, kComma))
        mFaceNames.push_back(UILowerString(UIUnicode::wideToNarrow(token)));

    for (size_t i = 0; i < mFaceNames.size(); ++i)
    {
        std::snprintf(buffer, sizeof(buffer), "FontFaces_%s_%s", UIUnicode::wideToNarrow(locale).c_str(), mFaceNames[i].get().c_str());
        UIString prefix;
        GetProperty(UILowerString(buffer), prefix);
        mFaces[mFaceNames[i]] = UILowerString(UIUnicode::wideToNarrow(prefix));
    }
    mLoaded = true;
}

UITextStyle *UITextStyleManager::GetTextStyle(const UIString &name) { return Lookup(UILowerString(UIUnicode::wideToNarrow(name))); }
UITextStyle *UITextStyleManager::GetTextStyle(const UINarrowString &name) { return Lookup(UILowerString(name)); }

UITextStyle *UITextStyleManager::Lookup(const UILowerString &key)
{
    if (!mLoaded)
        return nullptr;
    const UINarrowString requested = key.get();
    const UIString requestedWide = UIUnicode::narrowToWide(requested);

    // the face is everything before the last underscore, the size what follows it
    size_t after = 0;
    if (!requested.empty())
    {
        size_t underscore = requested.find('_');
        while (underscore != UINarrowString::npos)
        {
            after = underscore + 1;
            if (after >= requested.size())
                break;
            underscore = requested.find('_', after);
        }
    }
    const UINarrowString face = after == 0 ? requested : requested.substr(0, after - 1);
    const UINarrowString sizeText = requested.substr(after);
    int size = std::atoi(sizeText.c_str());
    const int step = size < 14 ? 1 : -1;
    char path[512];

    const auto found = [&](UIBaseObject *object) -> UITextStyle * {
        if (!object)
            return nullptr;
        UITextStyle *style = static_cast<UITextStyle *>(object);
        style->SetFontName(requestedWide);
        return style;
    };

    if (key.hash() != 0 && !requested.empty() && requested[0] == '/')
    {
        for (int s = size; s >= 11 && s <= 28; s += step)
        {
            std::snprintf(path, sizeof(path), "%s_%d", face.c_str(), s);
            if (UITextStyle *style = found(GetObjectFromPath(path, TUITextStyle)))
                return style;
        }
    }

    std::map<UILowerString, UILowerString>::const_iterator entry = mFaces.find(UILowerString(face));
    if (entry == mFaces.end())
    {
        entry = mFaces.find(UILowerString("default"));
        if (entry == mFaces.end())
            entry = mFaces.begin();
        if (entry == mFaces.end())
        {
            if (UIBaseObject *object = GetObjectFromPath("/Fonts.aurabesh_12", TUITextStyle))
            {
                *GetUIOutputStream() << "Returned bogus aurabesh_12 font because there was no default font\n";
                return found(object);
            }
            return nullptr;
        }
    }
    const UINarrowString prefix = entry->second.get();
    for (; size >= 11 && size <= 28; size += step)
    {
        std::snprintf(path, sizeof(path), "/Fonts.%s_%d", prefix.c_str(), size);
        if (UITextStyle *style = found(GetObjectFromPath(path, TUITextStyle)))
            return style;
    }
    return nullptr;
}

UIBaseObject *UITextStyleManagerLoader::Create() const { return &UITextStyleManager::GetInstance(); }
