// UIBaseObject.cpp -- see UIBaseObject.h for the layout / vtable.
#include "UIBaseObject.h"
#include "UIManager.h"

#include "UIOutputStream.h"
#include "UIUtils.h"

#include <atomic>
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <unordered_map>
#include <unordered_set>

const char *const UIBaseObject::TypeName = "BaseObject";
const UILowerString UIBaseObject::PropertyName::Name("Name");
const UILowerString UIBaseObject::PropertyName::SourceFile("ObjectLoadedFrom");

namespace
{
    // The per-object root cache (hash_map keyed by object pointer): GetRoot fills it, SetParent and the
    // destructor erase the entry (the map itself is created, its buckets by -- std::unordered_map here).
    // The cache is deliberately NOT invalidated when an ancestor is re-parented (same as the original).
    std::unordered_map<const UIBaseObject *, UIBaseObject *> &rootCache()
    {
        static std::unordered_map<const UIBaseObject *, UIBaseObject *> m;
        return m;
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
}

namespace
{
    std::atomic<long> s_liveObjects(0);   // diagnostics: constructed minus destroyed UI objects; atomic because objects may be built off the main thread

    // diagnostics: the registry of SWG_UI_CENSUS (see UIBaseObject.h).  Never destroyed: UI objects may outlive the static destructors.
    bool registryEnabled()
    {
        static const bool enabled = []() -> bool
        {
            const char *const value = std::getenv("SWG_UI_CENSUS");
            return value && *value && *value != '0';
        }();
        return enabled;
    }

    std::mutex &registryMutex()
    {
        static std::mutex *const mutex = new std::mutex;
        return *mutex;
    }

    std::unordered_set<const UIBaseObject *> &registry()
    {
        static std::unordered_set<const UIBaseObject *> *const objects = new std::unordered_set<const UIBaseObject *>;
        return *objects;
    }

    void registerObject(const UIBaseObject *object)
    {
        if (!registryEnabled())
            return;
        std::lock_guard<std::mutex> lock(registryMutex());
        registry().insert(object);
    }

    void unregisterObject(const UIBaseObject *object)
    {
        if (!registryEnabled())
            return;
        std::lock_guard<std::mutex> lock(registryMutex());
        registry().erase(object);
    }
}

long UIBaseObject::GetLiveObjectCount() { return s_liveObjects.load(std::memory_order_relaxed); }

bool UIBaseObject::IsLiveObjectRegistryEnabled() { return registryEnabled(); }

void UIBaseObject::GetLiveObjectCensus(const UIBaseObject *root, LiveObjectCensus &census, size_t maximumGroups)
{
    census = LiveObjectCensus();
    if (!registryEnabled())
        return;
    std::map<std::string, long> groups;
    std::unordered_map<const UIBaseObject *, long> tops;
    std::lock_guard<std::mutex> lock(registryMutex());
    for (const UIBaseObject *object : registry())
    {
        ++census.registered;
        // the chain to the top-most ancestor: the last two objects below the top name the group
        const UIBaseObject *below1 = nullptr;
        const UIBaseObject *below2 = nullptr;
        const UIBaseObject *top = object;
        while (top->mParent)
        {
            below2 = below1;
            below1 = top;
            top = top->mParent;
        }
        std::string key;
        if (top == root)
        {
            ++census.inTree;
            key = "/";
            if (below1)
                key += below1->GetName();
            if (below2)
                key += "/" + below2->GetName();
        }
        else
        {
            ++census.detached;
            ++tops[top];
            key = std::string("detached ") + top->GetTypeName() + " '" + top->GetName() + "'";
            if (below1)
                key += "/" + below1->GetName();
        }
        ++groups[key];
    }
    census.detachedTops = static_cast<long>(tops.size());
    census.groups.assign(groups.begin(), groups.end());
    std::sort(census.groups.begin(), census.groups.end(),
              [](const std::pair<std::string, long> &a, const std::pair<std::string, long> &b) { return a.second != b.second ? a.second > b.second : a.first < b.first; });
    if (census.groups.size() > maximumGroups)
        census.groups.resize(maximumGroups);
}

UIBaseObject::UIBaseObject() : mReferences(0), mName(), mParent(nullptr), mProperties(nullptr)
{
    ++s_liveObjects;
    registerObject(this);
}

// copies the name, then CopyPropertiesFrom -- called through the vtable of the *base* during construction
UIBaseObject::UIBaseObject(const UIBaseObject &rhs) : mReferences(0), mName(rhs.mName), mParent(nullptr), mProperties(nullptr)
{
    ++s_liveObjects;
    registerObject(this);
    UIBaseObject::CopyPropertiesFrom(rhs);
}

UIBaseObject::~UIBaseObject()
{
    --s_liveObjects;
    unregisterObject(this);
    delete mProperties;
    mProperties = nullptr;
    UIManager::CancelEffectorsForDestroyedObject(this);   // CancelEffectorsFor(this, false, TUIEffector)
    mParent = nullptr;
    rootCache().erase(this);
}

bool UIBaseObject::IsA(const UITypeID type) const { return type == TUIObject; }
const char *UIBaseObject::GetTypeName() const { return TypeName; }
void UIBaseObject::Destroy() { delete this; }                                     // virtual deleting destructor
void UIBaseObject::Attach(const UIBaseObject *) { ++mReferences; }

bool UIBaseObject::Detach(const UIBaseObject *)
{
    --mReferences;
    if (mReferences == 0)
    {
        Destroy();
        return true;
    }
    return false;
}

void UIBaseObject::SetName(const UINarrowString &in) { mName = in; }

bool UIBaseObject::IsName(const char *in) const
{
    return in && stricmpAscii(mName.c_str(), in) == 0;
}

bool UIBaseObject::IsName(const char *in, unsigned long length) const
{
    if (!in || length != mName.size())
        return false;
    for (unsigned long i = 0; i < length; ++i)
        if (UICType::toLower(static_cast<unsigned char>(mName[i])) != UICType::toLower(static_cast<unsigned char>(in[i])))
            return false;
    return true;
}

namespace
{
    // sort + unique with the UILowerString ordering (alphabetical, case-insensitive), as in the original
    void sortUniqueV1(UIBaseObject::UIPropertyNameVector &v)
    {
        std::sort(v.begin(), v.end());
        v.erase(std::unique(v.begin(), v.end()), v.end());
    }

    // New code, off unless [ClientImprovements] smoothPlay turns it on (UIBaseObject::SetFastPropertyNames): the sorted lists of the name lists a thread sorted before.
    // The sorted, unique list is a pure function of the names in the input (a UILowerString is its hash; the string a hash stands for is registered when the
    // key is made and never changes, and names that compare equal have the same hash): an input of the same hashes in the same order gets the remembered
    // list, exactly the one the sort gives.  GetLinkPropertyNames / GetPropertyNames build the same lists for every widget of a class.
    std::atomic<bool> s_fastPropertyNames(false);

    struct NameListEntry
    {
        bool used = false;
        uint32_t hash = 0;
        std::vector<uint32_t> input;
        UIBaseObject::UIPropertyNameVector output;
    };
    const size_t kNameListEntries = 64;
    thread_local NameListEntry *t_nameLists = nullptr;      // allocated by the thread's first sort, never freed

    void sortUnique(UIBaseObject::UIPropertyNameVector &v)
    {
        if (!s_fastPropertyNames.load(std::memory_order_relaxed))
        {
            sortUniqueV1(v);
            return;
        }
        uint32_t h = 2166136261u;
        for (size_t i = 0; i < v.size(); ++i)
            h = (h ^ v[i].hash()) * 16777619u;
        h ^= static_cast<uint32_t>(v.size()) * 0x9e3779b9u;
        h ^= h >> 15;
        if (!t_nameLists)
            t_nameLists = new NameListEntry[kNameListEntries];
        NameListEntry &e = t_nameLists[(h ^ (h >> 8)) & (kNameListEntries - 1)];
        if (e.used && e.hash == h && e.input.size() == v.size())
        {
            bool same = true;
            for (size_t i = 0; i < v.size() && same; ++i)
                same = e.input[i] == v[i].hash();
            if (same)
            {
                v = e.output;
                return;
            }
        }
        e.input.resize(v.size());
        for (size_t i = 0; i < v.size(); ++i)
            e.input[i] = v[i].hash();
        sortUniqueV1(v);
        e.output = v;
        e.hash = h;
        e.used = true;
    }
}

void UIBaseObject::SetFastPropertyNames(bool enabled) { s_fastPropertyNames.store(enabled); }
bool UIBaseObject::GetFastPropertyNames() { return s_fastPropertyNames.load(); }

void UIBaseObject::GetLinkPropertyNames(UIPropertyNameVector &in) const
{
    sortUnique(in);
}

void UIBaseObject::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    if (!forCopy)
        in.push_back(PropertyName::Name);
    if (mProperties)
        for (UIPropertyNameMap::const_iterator i = mProperties->begin(); i != mProperties->end(); ++i)
            in.push_back(i->first);
    sortUnique(in);
}

bool UIBaseObject::SetPropertyBoolean(const UILowerString &name, bool value)
{
    UIString str;
    return UIUtils::FormatBoolean(str, value) && SetProperty(name, str);
}

bool UIBaseObject::SetPropertyColor(const UILowerString &name, const UIColor &value)
{
    UIString str;
    return UIUtils::FormatColor(str, value) && SetProperty(name, str);
}

bool UIBaseObject::SetPropertyFloat(const UILowerString &name, float value)
{
    UIString str;
    return UIUtils::FormatFloat(str, value) && SetProperty(name, str);
}

bool UIBaseObject::SetPropertyInteger(const UILowerString &name, int value)
{
    UIString str;
    return UIUtils::FormatInteger(str, value) && SetProperty(name, str);
}

bool UIBaseObject::SetPropertyLong(const UILowerString &name, long value)
{
    UIString str;
    return UIUtils::FormatLong(str, value) && SetProperty(name, str);
}

bool UIBaseObject::SetPropertyNarrow(const UILowerString &name, const UINarrowString &value)
{
    return SetProperty(name, UIUnicode::narrowToWide(value));
}

bool UIBaseObject::SetPropertyPoint(const UILowerString &name, const UIPoint &value)
{
    UIString str;
    return UIUtils::FormatPoint(str, value) && SetProperty(name, str);
}

bool UIBaseObject::SetPropertyRect(const UILowerString &name, const UIRect &value)
{
    UIString str;
    return UIUtils::FormatRect(str, value) && SetProperty(name, str);
}

bool UIBaseObject::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name.startsWith('/'))
    {
        UIBaseObject *root = GetRoot();
        if (root)
            return root->SetProperty(UILowerString(name.c_str() + 1), value);
        return SetProperty(UILowerString(name.c_str() + 1), value);
    }
    if (name.equals("../", 3))
    {
        if (mParent)
            return mParent->SetProperty(UILowerString(name.c_str() + 3), value);
        return false;
    }
    if (name.equals("parent.", 7))
    {
        if (mParent)
            return mParent->SetProperty(UILowerString(name.c_str() + 7), value);
        return false;
    }
    if (name == PropertyName::Name)
    {
        SetName(UIUnicode::wideToNarrow(value));
        return true;
    }
    if (value.empty())
    {
        RemoveProperty(name);
        return true;
    }
    if (!mProperties)
        mProperties = new UIPropertyNameMap;
    const UIPropertyNameMap::iterator it = mProperties->find(name);
    if (it != mProperties->end())
    {
        it->second = value;
        return true;
    }
    mProperties->insert(UIPropertyNameMap::value_type(name, value));
    return true;
}

bool UIBaseObject::GetProperty(const UILowerString &name, UIString &value) const
{
    {
        const size_t sep = name.get().find('.');
        if (!name.get().empty() && sep != std::string::npos)
        {
            UIObjectList children;
            GetChildren(children);
            for (UIObjectList::const_iterator o = children.begin(); o != children.end(); ++o)
            {
                UIBaseObject *obj = *o;
                if (obj->IsName(name.c_str(), static_cast<unsigned long>(sep)))
                    return obj->GetProperty(UILowerString(name.get().substr(sep + 1)), value);
            }
        }
    }
    if (name.startsWith('/'))
    {
        UIBaseObject *root = GetRoot();
        if (root)
            return root->GetProperty(UILowerString(name.c_str() + 1), value);
        return GetProperty(UILowerString(name.c_str() + 1), value);
    }
    if (name.equals("../", 3))
    {
        if (mParent)
            return mParent->GetProperty(UILowerString(name.c_str() + 3), value);
        return false;
    }
    if (name.equals("parent.", 7))
    {
        if (mParent)
            return mParent->GetProperty(UILowerString(name.c_str() + 7), value);
        return false;
    }
    if (name == PropertyName::Name)
    {
        value = UIUnicode::narrowToWide(mName);
        return true;
    }
    if (mProperties)
    {
        const UIPropertyNameMap::const_iterator i = mProperties->find(name);
        if (i == mProperties->end())
            return false;
        value = i->second;
        return true;
    }
    return false;
}

// Typed getters: GetProperty, then the matching UIUtils parser
bool UIBaseObject::GetPropertyBoolean(const UILowerString &name, bool &value) const
{
    UIString s;
    return GetProperty(name, s) && UIUtils::ParseBoolean(s, value);
}

bool UIBaseObject::GetPropertyLong(const UILowerString &name, long &value) const
{
    UIString s;
    return GetProperty(name, s) && UIUtils::ParseLong(s, value);
}

bool UIBaseObject::GetPropertyInteger(const UILowerString &name, int &value) const
{
    UIString s;
    if (!GetProperty(name, s))
        return false;
    long tmp = 0;
    if (!UIUtils::ParseLong(s, tmp))
        return false;
    value = static_cast<int>(tmp);
    return true;
}

bool UIBaseObject::GetPropertyFloat(const UILowerString &name, float &value) const
{
    UIString s;
    return GetProperty(name, s) && UIUtils::ParseFloat(s, value);
}

bool UIBaseObject::GetPropertyPoint(const UILowerString &name, UIPoint &value) const
{
    UIString s;
    return GetProperty(name, s) && UIUtils::ParsePoint(s, value);
}

bool UIBaseObject::GetPropertyRect(const UILowerString &name, UIRect &value) const
{
    UIString s;
    return GetProperty(name, s) && UIUtils::ParseRect(s, value);
}

bool UIBaseObject::GetPropertyColor(const UILowerString &name, UIColor &value) const
{
    UIString s;
    return GetProperty(name, s) && UIUtils::ParseColor(s, value);
}

bool UIBaseObject::GetPropertyColorOrPalette(const UILowerString &name, UIColor &value) const
{
    if (GetPropertyColor(name, value))
        return true;
    // palette fallback: UIPalette::GetInstance->FindColor(<property name>), see UIUtils::FindPaletteColor
    return UIUtils::FindPaletteColor(name.get(), value);
}

bool UIBaseObject::GetPropertyNarrow(const UILowerString &name, UINarrowString &value) const
{
    UIString wide;
    if (!GetProperty(name, wide))
        return false;
    value = UIUnicode::wideToNarrow(wide);
    return true;
}

void UIBaseObject::CopyPropertiesFrom(const UIBaseObject &rhs)
{
    SetName(rhs.GetName());
    UIPropertyNameVector source;
    rhs.GetPropertyNames(source, true);
    UIString value;
    for (UIPropertyNameVector::const_iterator i = source.begin(); i != source.end(); ++i)
    {
        value.clear();
        rhs.GetProperty(*i, value);
        SetProperty(*i, value);
    }
}

bool UIBaseObject::RemoveProperty(const UILowerString &name)
{
    if (!mProperties)
        return false;
    const UIPropertyNameMap::iterator i = mProperties->find(name);
    if (i == mProperties->end())
        return false;
    mProperties->erase(i);
    return true;
}

void UIBaseObject::PurgeProperty(const UILowerString &name)
{
    RemoveProperty(name);
    UIObjectList children;
    GetChildren(children);
    for (UIObjectList::iterator i = children.begin(); i != children.end(); ++i)
        (*i)->PurgeProperty(name);
}

bool UIBaseObject::IsPropertyRemovable(const UILowerString &name) const
{
    if (!mProperties)
        return false;
    return mProperties->find(name) != mProperties->end();
}

bool UIBaseObject::HasProperty(const UILowerString &name) const
{
    UIString value;
    return GetProperty(name, value);
}

void UIBaseObject::SetParent(UIBaseObject *newParent)
{
    if (mParent != newParent)
    {
        rootCache().erase(this);
        mParent = newParent;
    }
}

UIBaseObject *UIBaseObject::GetRoot() const
{
    const auto it = rootCache().find(this);
    if (it != rootCache().end())
        return it->second;
    UIBaseObject *root = const_cast<UIBaseObject *>(this);
    while (root && root->GetParent())
        root = root->GetParent();
    rootCache()[this] = root;
    return root;
}

UIBaseObject *UIBaseObject::GetParent(UITypeID type)
{
    return (mParent && mParent->IsA(type)) ? mParent : nullptr;
}

const UIBaseObject *UIBaseObject::GetParent(UITypeID type) const
{
    return (mParent && mParent->IsA(type)) ? mParent : nullptr;
}

bool UIBaseObject::isAncestor(const UIBaseObject *widget) const
{
    const UIBaseObject *parent = GetParent();
    while (parent && widget != parent)
        parent = parent->GetParent();
    return widget == parent;
}

UIBaseObject *UIBaseObject::GetChild(const char *) const { return nullptr; }
bool UIBaseObject::AddChild(UIBaseObject *) { return false; }
bool UIBaseObject::RemoveChild(UIBaseObject *) { return false; }
void UIBaseObject::SelectChild(UIBaseObject *) {}
void UIBaseObject::GetChildren(UIObjectList &) const {}
unsigned long UIBaseObject::GetChildCount() const { return 0; }
void UIBaseObject::ResetLocalizedStrings() {}
void UIBaseObject::MinimizeResources() {}
bool UIBaseObject::CanChildMove(UIBaseObject *, ChildMovementDirection) { return false; }
bool UIBaseObject::MoveChild(UIBaseObject *, ChildMovementDirection) { return false; }

void UIBaseObject::RemoveFromParent()
{
    if (!mParent)
    {
        // original: debug warning "Tried to detach the object without a parent." through the engine report channel
        *GetUIOutputStream() << "Tried to detach the object without a parent.\n";
        return;
    }
    if (!mParent->RemoveChild(this))
        mParent = nullptr;
}

// path from `this` to `other`: "a.b.c", with a leading '/' when the junction is the root
void UIBaseObject::GetPathTo(UINarrowString &path, const UIBaseObject *other) const
{
    if (!other)
    {
        path.clear();
        return;
    }
    path = other->GetName();
    const UIBaseObject *search = this;
    while (search)
    {
        const UIBaseObject *junction = other->GetParent();
        while (junction)
        {
            if (junction == search)
            {
                const UIBaseObject *section = other->GetParent();
                while (section != junction)
                {
                    path.insert(path.begin(), 1, '.');
                    path.insert(0, section->GetName());
                    section = section->GetParent();
                }
                if (!junction->GetParent())
                    path.insert(path.begin(), 1, '/');
                return;
            }
            junction = junction->GetParent();
        }
        search = search->GetParent();
    }
}

void UIBaseObject::GetPathTo(UIString &out, const UIBaseObject *other) const
{
    UINarrowString narrow;
    GetPathTo(narrow, other);
    out = UIUnicode::narrowToWide(narrow);
}

const UINarrowString UIBaseObject::GetFullPath() const
{
    UINarrowString str = GetName();
    const UIBaseObject *obj = this;
    while ((obj = obj->GetParent()) != nullptr)
    {
        if (obj->GetParent())
            str = obj->GetName() + "." + str;
    }
    return "/" + str;
}

UIBaseObject *UIBaseObject::GetObjectFromPath(const char *objectName) const
{
    if (objectName == nullptr || *objectName == 0)
        return nullptr;
    if (*objectName == '/')
    {
        const UIBaseObject *root = GetRoot();
        return root ? root->GetObjectFromPath(objectName + 1) : nullptr;
    }
    const UIBaseObject *search = this;
    while (search)
    {
        if (!stricmpAscii(objectName, "this") || !stricmpAscii(objectName, search->mName.c_str()))
            return const_cast<UIBaseObject *>(search);
        UIBaseObject *o = search->GetChild(objectName);
        if (o)
            return o;
        search = search->GetParent();
    }
    return nullptr;
}

UIBaseObject *UIBaseObject::GetObjectFromPath(const char *objectName, UITypeID type) const
{
    UIBaseObject *found = GetObjectFromPath(objectName);
    return (found && found->IsA(type)) ? found : nullptr;
}

UIBaseObject *UIBaseObject::GetObjectFromPath(const UIString &str) const
{
    return GetObjectFromPath(UIUnicode::wideToNarrow(str).c_str());
}

UIBaseObject *UIBaseObject::GetObjectFromPath(const UIString &str, UITypeID type) const
{
    return GetObjectFromPath(UIUnicode::wideToNarrow(str).c_str(), type);
}

void UIBaseObject::Link()
{
    UIPropertyNameVector names;
    GetLinkPropertyNames(names);
    UIString value;
    for (UIPropertyNameVector::const_iterator i = names.begin(); i != names.end(); ++i)
    {
        value.clear();
        if (GetProperty(*i, value))
        {
            if (mProperties)
            {
                const UIPropertyNameMap::iterator it = mProperties->find(PropertyName::Name);
                if (it != mProperties->end())
                    mProperties->erase(it);
            }
            SetProperty(*i, value);
        }
    }
    if (mProperties && mProperties->empty())
    {
        delete mProperties;
        mProperties = nullptr;
    }
}

UIBaseObject *UIBaseObject::DuplicateObject() const
{
    UIBaseObject *copy = Clone();
    if (!copy)
        return nullptr;
    copy->CopyPropertiesFrom(*this);
    UIObjectList children;
    GetChildren(children);
    for (UIObjectList::const_iterator it = children.begin(); it != children.end(); ++it)
    {
        UIBaseObject *dupe = (*it)->DuplicateObject();
        if (dupe)
            copy->AddChild(dupe);
    }
    return copy;
}
