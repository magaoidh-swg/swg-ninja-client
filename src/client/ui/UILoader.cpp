// UILoader.cpp -- see UILoader.h for the reconstruction notes.
#include "UILoader.h"

#include "UIButton.h"
#include "UICheckbox.h"
#include "UILoaderSetup.h"
#include "UIOutputStream.h"
#include "UIPage.h"
#include "UIText.h"
#include "UITextbox.h"
#include "UIManager.h"
#include "UIUnknown.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>

namespace
{
    // message strings
    const char *const UnwrappedData = "Encountered data outside of container tags";
    const char *const BadDataInTag1 = "Encountered data in tag '";
    const char *const BadDataInTag2 = "', tags of that type cannot contain data";
    const char *const BadTagInTag1 = "Encountered tag in tag '";
    const char *const BadTagInTag2 = "', tags of that type cannot contain other tags";
    const char *const TagInFailedContainer1 = "Warning: Encountered tag '";
    const char *const TagInFailedContainer2 = "' in container '";
    const char *const TagInFailedContainer3 = "', the container failed to create so the contained object will be ignored.";
    const char *const UnmatchedEndContainer = "Encountered unmatched end of container";
    const char *const UnmatchedEndContainerExpected1 = "Encountered </";
    const char *const UnmatchedEndContainerExpected2 = "> which does not close open container '";
    const char *const UnmatchedEndContainerExpected3 = "' of type ";
    const char *const UnclosedContainer1 = "End of file encountered, container '";
    const char *const UnclosedContainer2 = "' was not closed";
    const char *const ObjectCreationFailed1 = "Creation of object having type '";
    const char *const ObjectCreationFailed2 = "' failed";

    std::function<unsigned long()> &tickSource()
    {
        static std::function<unsigned long()> s = []() -> unsigned long {
            using namespace std::chrono;
            return static_cast<unsigned long>(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
        };
        return s;
    }

    int stricmpAscii(const char *a, const char *b)
    {
        for (;; ++a, ++b)
        {
            const unsigned ca = UICType::toLower(static_cast<unsigned char>(*a));
            const unsigned cb = UICType::toLower(static_cast<unsigned char>(*b));
            if (ca != cb)
                return ca < cb ? -1 : 1;
            if (ca == 0)
                return 0;
        }
    }

    struct LoadInfo { long tickTotal; int count; };
    std::map<UILowerString, LoadInfo> &loadMap() { static std::map<UILowerString, LoadInfo> m; return m; }
}

bool UILoader::NoCaseLess::operator()(const std::string &a, const std::string &b) const { return stricmpAscii(a.c_str(), b.c_str()) < 0; }

void UILoader::SetTickSource(std::function<unsigned long()> source)
{
    if (source)
        tickSource() = source;
}

UILoader::UILoader()
{
    UILoaderSetup::performSetup(*this);
}

UILoader::~UILoader() {}

void UILoader::AddToken(const char *name, const UILoaderExtension *constructor) { mConstructorMap[name] = constructor; }

bool UILoader::HasToken(const char *name) const { return mConstructorMap.find(name) != mConstructorMap.end(); }

UIBaseObject *UILoader::CreateObject(const char *name)
{
    const UIConstructorMap::iterator it = mConstructorMap.find(name);
    if (it != mConstructorMap.end())
        return it->second->Create();
    return nullptr;
}

bool UILoader::LoadStringFromResource(const UINarrowString &resourceName, UINarrowString &out)
{
    FILE *fp = std::fopen(resourceName.c_str(), "rb");
    if (!fp)
        return false;
    std::fseek(fp, 0, SEEK_END);
    const long len = std::ftell(fp);
    std::fseek(fp, 0, SEEK_SET);
    char *raw = new char[static_cast<size_t>(len) + 1];
    std::fread(raw, static_cast<size_t>(len), 1, fp);
    raw[len] = 0;
    std::fclose(fp);
    out = raw;   // C-string assignment: truncated at the first NUL byte, as in the original
    delete[] raw;
    return true;
}

bool UILoader::LoadFromResource(const UINarrowString &resourceName, UIObjectList &topLevelObjects, bool setSourceFileProperty)
{
    const unsigned long tickStart = tickSource()();
    for (std::vector<std::string>::iterator i = mIncludes.begin(); i != mIncludes.end(); ++i)
    {
        if (*i == resourceName)
        {
            *GetUIOutputStream() << " :: Circular include of resource '" << resourceName << "'.  Include stack was:\n";
            for (std::vector<std::string>::iterator j = mIncludes.begin(); j != mIncludes.end(); ++j)
                *GetUIOutputStream() << "   " << *j << '\n';
            return false;
        }
    }
    if (mIncludeHistory.find(resourceName) != mIncludeHistory.end())
        return true;
    mIncludes.push_back(resourceName);
    mIncludeHistory.insert(resourceName);

    UINarrowString data;
    if (!LoadStringFromResource(resourceName, data))
    {
        *GetUIOutputStream() << " :: Could not access resource " << resourceName << '\n';
        return false;
    }
    const bool rc = LoadFromString(data, topLevelObjects, setSourceFileProperty);
    mIncludes.pop_back();
    if (!rc)
        *GetUIOutputStream() << " :: Failed to load data from resource: " << resourceName << "\n";
    const unsigned long tickEnd = tickSource()();
    *GetUIOutputStream() << " :: UI_LOAD_TIME " << resourceName << " " << static_cast<int>(tickEnd - tickStart) << "\n";
    return rc;
}

namespace
{
    UILoader::TemplateTokenHook &templateTokenHook()
    {
        static UILoader::TemplateTokenHook hook = nullptr;
        return hook;
    }
}

void UILoader::SetTemplateTokenHook(TemplateTokenHook hook) { templateTokenHook() = hook; }

bool UILoader::LoadFromString(const UINarrowString &data, UIObjectList &topLevelObjects, bool setSourceFileProperty)
{
    bool processingInclude = false;
    UILoaderToken nextToken;
    for (UINarrowString::const_iterator p = data.begin(); p != data.end();)
    {
        UINarrowString parseError;
        if (!nextToken.CreateFromXML(data, p, parseError))
        {
            if (parseError.empty())
                continue;
            *GetUIOutputStream() << " :: Bad data at position " << static_cast<int>(p - data.begin()) << "\n";
            *GetUIOutputStream() << " :: " << parseError << '\n';
            return false;
        }
        const UINarrowString narrowHeader = UIUnicode::wideToNarrow(nextToken.Header);
        // a <Template> container keeps its tokens raw: the end tag </Template> closes it, every other token goes to UITemplate::AddToken
        if (!mContainerStack.empty() && mContainerStack.back() && mContainerStack.back()->IsA(TUITemplate) && templateTokenHook())
        {
            if (nextToken.IsEndContainer && !stricmpAscii(narrowHeader.c_str(), "template"))
            {
                mContainerNameStack.pop();
                mContainerTypeStack.pop();
                mContainerStack.pop_back();
            }
            else
                templateTokenHook()(*mContainerStack.back(), nextToken);
            continue;
        }
        if (nextToken.IsContainer && !stricmpAscii(narrowHeader.c_str(), "include"))
            processingInclude = true;
        else if (nextToken.IsEndContainer && !stricmpAscii(narrowHeader.c_str(), "include"))
            processingInclude = false;
        else if (nextToken.IsData && processingInclude)
        {
            if (!LoadFromResource(narrowHeader, topLevelObjects, setSourceFileProperty))
            {
                *GetUIOutputStream() << " :: Failed to load data from included resource: " << narrowHeader << "\n";
                return false;
            }
        }
        else
        {
            UIBaseObject *o = nullptr;
            if (!LoadFromToken(nextToken, o, setSourceFileProperty))
            {
                *GetUIOutputStream() << " :: Failed to load from token:\n" << nextToken.Header << "\n";
                return false;
            }
            if (o)
                topLevelObjects.push_back(o);
        }
    }
    if (mIncludes.size() <= 1)
    {
        while (!mContainerStack.empty())
        {
            *GetUIOutputStream() << " :: " << UnclosedContainer1 << mContainerNameStack.top() << UnclosedContainer2 << '\n';
            mContainerNameStack.pop();
            mContainerTypeStack.pop();
            mContainerStack.pop_back();
        }
    }
    return true;
}

bool UILoader::LoadFromToken(const UILoaderToken &token, UIBaseObject *&topLevelObjectOut, bool setSourceFileProperty)
{
    topLevelObjectOut = nullptr;
    const UINarrowString narrowHeader = UIUnicode::wideToNarrow(token.Header);

    if (token.IsData)
    {
        if (mContainerStack.empty())
            *GetUIOutputStream() << UnwrappedData << '\n';
        else
        {
            UIBaseObject *o = mContainerStack.back();
            if (!o)
            {
                if (mContainerNameStack.top().empty())
                    *GetUIOutputStream() << "Warning: Encountered data '" << narrowHeader << "' in unnamed container of type '"
                                         << mContainerTypeStack.top()
                                         << "', the container failed to create so the contained data will be ignored.\n";
                else
                    *GetUIOutputStream() << "Warning: Encountered data '" << narrowHeader << "' in container '" << mContainerNameStack.top()
                                         << "', the container failed to create so the contained data will be ignored.\n";
            }
            // the text widgets take the data as their text (IsA 0x23, 0x24, 0x0e, 0x0f in that order)
            else if (o->IsA(TUIText))
                static_cast<UIText *>(o)->SetText(token.Header);
            else if (o->IsA(TUITextbox))
                static_cast<UITextbox *>(o)->SetText(token.Header);
            else if (o->IsA(TUIButton))
                static_cast<UIButton *>(o)->SetText(token.Header);
            else if (o->IsA(TUICheckbox))
                static_cast<UICheckbox *>(o)->SetText(token.Header);
            else
                *GetUIOutputStream() << BadDataInTag1 << mContainerNameStack.top() << BadDataInTag2 << '\n';
        }
        return true;
    }
    if (token.IsEndContainer)
    {
        if (mContainerStack.empty())
            *GetUIOutputStream() << UnmatchedEndContainer << '\n';
        else
        {
            if (mContainerTypeStack.top() == narrowHeader)
            {
                mContainerNameStack.pop();
                mContainerTypeStack.pop();
                mContainerStack.pop_back();
            }
            else
            {
                *GetUIOutputStream() << UnmatchedEndContainerExpected1 << narrowHeader;
                *GetUIOutputStream() << UnmatchedEndContainerExpected2 << mContainerNameStack.top();
                *GetUIOutputStream() << UnmatchedEndContainerExpected3 << mContainerTypeStack.top() << '\n';
            }
        }
        return true;
    }

    UINarrowString objectName;
    const UILoaderToken::UIStringMap::const_iterator nameAttribute = token.Attributes.find(UIBaseObject::PropertyName::Name);
    if (nameAttribute != token.Attributes.end())
        objectName = UIUnicode::wideToNarrow(nameAttribute->second);

    UIBaseObject *newObject = nullptr;
    const UIConstructorMap::iterator ctor = mConstructorMap.find(narrowHeader);
    if (ctor == mConstructorMap.end())
    {
        UIUnknown *unknown = new UIUnknown;
        unknown->SetTypeName(narrowHeader);
        newObject = unknown;
        // diagnostics (not in the original): once per tag, a class this reconstruction does not have yet
        UIManager::reportUnimplemented((std::string("UILoader: no class for the tag <") + narrowHeader + "> (a UIUnknown stands in)").c_str());
    }
    else
        newObject = ctor->second->Create();

    if (!newObject)
    {
        *GetUIOutputStream() << ObjectCreationFailed1 << narrowHeader << ObjectCreationFailed2 << '\n';
        if (token.IsContainer)
        {
            mContainerNameStack.push(objectName);
            mContainerTypeStack.push(narrowHeader);
            mContainerStack.push_back(nullptr);
        }
        return true;
    }

    newObject->SetName(objectName);
    if (setSourceFileProperty)
    {
        if (mIncludes.empty())
            newObject->SetProperty(UIBaseObject::PropertyName::SourceFile, UIString());
        else
            newObject->SetProperty(UIBaseObject::PropertyName::SourceFile, UIUnicode::narrowToWide(mIncludes.back()));
    }
    if (mContainerNameStack.empty())
        topLevelObjectOut = newObject;
    if (!mContainerStack.empty())
        newObject->SetParent(mContainerStack.back());

    for (UILoaderToken::UIStringMap::const_iterator attrib = token.Attributes.begin(); attrib != token.Attributes.end(); ++attrib)
        newObject->SetProperty(attrib->first, attrib->second);

    AddToCurrentContainer(token, newObject);
    if (token.IsContainer)
    {
        mContainerNameStack.push(objectName);
        mContainerTypeStack.push(narrowHeader);
        mContainerStack.push_back(newObject);
    }

    // per-type load statistics for the " :: UI_LOAD_TYPE" report of LoadRootPage (timings are not reproduced: the tick delta is 0 here)
    LoadInfo &li = loadMap()[UILowerString(narrowHeader)];
    ++li.count;
    return true;
}

bool UILoader::AddToCurrentContainer(const UILoaderToken &token, UIBaseObject *newObject)
{
    if (mContainerStack.empty())
        return false;
    UIBaseObject *o = mContainerStack.back();
    if (!o)
        *GetUIOutputStream() << TagInFailedContainer1 << token.Header << TagInFailedContainer2 << mContainerNameStack.top() << TagInFailedContainer3 << '\n';
    else if (!o->AddChild(newObject))
    {
        *GetUIOutputStream() << BadTagInTag1 << mContainerNameStack.top() << BadTagInTag2 << '\n';
        return false;
    }
    return true;
}

UIPage *UILoader::LoadRootPage(const UINarrowString &resourceName)
{
    loadMap().clear();
    UIObjectList topLevelObjects;
    LoadFromResource(resourceName, topLevelObjects);
    for (std::map<UILowerString, LoadInfo>::const_iterator it = loadMap().begin(); it != loadMap().end(); ++it)
    {
        char buf[256];
        std::snprintf(buf, sizeof(buf), ":: UI_LOAD_TYPE: %30s %5d %5d %2.5f\n", it->first.get().c_str(), it->second.count,
                      static_cast<int>(it->second.tickTotal),
                      static_cast<double>(static_cast<float>(it->second.tickTotal) / static_cast<float>(it->second.count)));
        *GetUIOutputStream() << buf;
    }
    Lint();
    int numDestroyed = 0;
    for (UIObjectList::iterator i = topLevelObjects.begin(); i != topLevelObjects.end(); ++i)
    {
        UIBaseObject *o = *i;
        if (o->IsA(TUIPage))
            return static_cast<UIPage *>(o);
        if (o->GetRefCount() == 0)
        {
            o->Destroy();
            ++numDestroyed;
        }
    }
    *GetUIOutputStream() << " :: UI_LOAD_CLEANUP_DESTROY: " << numDestroyed << "\n";
    return nullptr;
}
