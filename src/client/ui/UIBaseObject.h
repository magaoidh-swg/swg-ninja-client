// UIBaseObject.h -- root of the UI object model: name, parent, string property map, reference count, path lookup.
//
// Recovered object layout (x86, STLport):  +0 vptr  +4 u16 mReferences  +8 std::string mName (begin,end,cap)  +0x14 mParent  +0x18 mProperties*
//   0x1c bytes.  UIBaseObject constructor, copy constructor, destructor (scalar-deleting dtor is the LAST vtable slot).
//
// Recovered vtable:  [0] IsA  [1] GetTypeName ("BaseObject")  [2] Clone (pure)  [3] Destroy
//   [4] Attach  [5] Detach  [6] GetPropertyNames  [7] GetLinkPropertyNames
//   [8] RemoveProperty(const char*)  [9] RemoveProperty  [10] SetProperty(const char*)  [11] SetProperty
//   [12] GetProperty(const char*)  [13] GetProperty  [14] ResetLocalizedStrings  [15] CopyPropertiesFrom
//   [16] AddChild  [17] RemoveChild  [18] SelectChild  [19] GetChild  [20] GetChildren
//   [21] GetChildCount  [22] RemoveFromParent  [23] MinimizeResources  [24] CanChildMove
//   [25] MoveChild  [26] Link  [27] DuplicateObject  [28] destructor (pure in the base).
// is IsA, not the destructor: the destructor is slot 28.
#ifndef SWG_CLIENT_UI_UIBASEOBJECT_H
#define SWG_CLIENT_UI_UIBASEOBJECT_H

#include "UILowerString.h"
#include "UIString.h"
#include "UITypeID.h"
#include "UITypes.h"

#include <list>
#include <map>
#include <string>
#include <vector>

class UIBaseObject
{
public:
    typedef std::map<UILowerString, UIString> UIPropertyNameMap;
    typedef std::vector<UILowerString> UIPropertyNameVector;
    typedef std::list<UIBaseObject *> UIObjectList;
    typedef std::vector<UIBaseObject *> UIObjectVector;

    struct PropertyName
    {
        static const UILowerString Name;          // "Name"
        static const UILowerString SourceFile;    // "ObjectLoadedFrom"
    };

    enum ChildMovementDirection { Up, Down, Top, Bottom };

    static const char *const TypeName;            // "BaseObject"

    UIBaseObject();

    virtual bool IsA(const UITypeID type) const;                                   // [0]
    virtual const char *GetTypeName() const;                                       // [1]
    virtual UIBaseObject *Clone() const = 0;                                       // [2]
    virtual void Destroy();                                                        // [3] delete this
    virtual void Attach(const UIBaseObject *);                                     // [4]
    virtual bool Detach(const UIBaseObject *);                                     // [5]
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;     // [6]
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;               // [7]
    virtual bool RemoveProperty(const UILowerString &name);                        // [9]
    virtual bool SetProperty(const UILowerString &name, const UIString &value);    // [11]
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;    // [13]
    virtual void ResetLocalizedStrings();                                          // [14]
    virtual void CopyPropertiesFrom(const UIBaseObject &rhs);                      // [15]
    virtual bool AddChild(UIBaseObject *);                                         // [16]
    virtual bool RemoveChild(UIBaseObject *);                                      // [17]
    virtual void SelectChild(UIBaseObject *);                                      // [18]
    virtual UIBaseObject *GetChild(const char *objectName) const;                  // [19]
    virtual void GetChildren(UIObjectList &) const;                                // [20]
    virtual unsigned long GetChildCount() const;                                   // [21]
    virtual void RemoveFromParent();                                               // [22]
    virtual void MinimizeResources();                                              // [23]
    virtual bool CanChildMove(UIBaseObject *, ChildMovementDirection);             // [24]
    virtual bool MoveChild(UIBaseObject *, ChildMovementDirection);                // [25]
    virtual void Link();                                                           // [26]
    virtual UIBaseObject *DuplicateObject() const;                                 // [27]

    unsigned short GetRefCount() const { return mReferences; }

    void SetName(const UINarrowString &);
    const UINarrowString &GetName() const { return mName; }
    bool IsName(const char *str) const;                       // case-insensitive
    bool IsName(const char *str, unsigned long length) const;

    bool HasProperty(const UILowerString &) const;
    bool IsPropertyRemovable(const UILowerString &) const;
    void PurgeProperty(const UILowerString &);

    bool SetPropertyBoolean(const UILowerString &, bool);
    bool SetPropertyColor(const UILowerString &, const UIColor &);
    bool SetPropertyFloat(const UILowerString &, float);
    bool SetPropertyInteger(const UILowerString &, int);      // shares the long formatter
    bool SetPropertyLong(const UILowerString &, long);
    bool SetPropertyNarrow(const UILowerString &, const UINarrowString &);
    bool SetPropertyPoint(const UILowerString &, const UIPoint &);
    bool SetPropertyRect(const UILowerString &, const UIRect &);

    bool GetPropertyBoolean(const UILowerString &, bool &) const;
    bool GetPropertyColor(const UILowerString &, UIColor &) const;
    bool GetPropertyColorOrPalette(const UILowerString &, UIColor &) const;
    bool GetPropertyFloat(const UILowerString &, float &) const;
    bool GetPropertyInteger(const UILowerString &, int &) const;
    bool GetPropertyLong(const UILowerString &, long &) const;
    bool GetPropertyNarrow(const UILowerString &, UINarrowString &) const;
    bool GetPropertyPoint(const UILowerString &, UIPoint &) const;
    bool GetPropertyRect(const UILowerString &, UIRect &) const;

    UIPropertyNameMap *GetPropertyMap() { return mProperties; }
    const UIPropertyNameMap *GetPropertyMap() const { return mProperties; }

    void SetParent(UIBaseObject *);                           // also invalidates the cached root
    UIBaseObject *GetParent() { return mParent; }
    const UIBaseObject *GetParent() const { return mParent; }
    UIBaseObject *GetParent(UITypeID);
    const UIBaseObject *GetParent(UITypeID) const;
    bool isAncestor(const UIBaseObject *) const;
    UIBaseObject *GetRoot() const;                            // cached per object until SetParent

    void GetPathTo(UINarrowString &, const UIBaseObject *) const;
    void GetPathTo(UIString &, const UIBaseObject *) const;
    const UINarrowString GetFullPath() const;

    UIBaseObject *GetObjectFromPath(const char *str) const;
    UIBaseObject *GetObjectFromPath(const char *str, UITypeID) const;
    UIBaseObject *GetObjectFromPath(const UIString &str) const;
    UIBaseObject *GetObjectFromPath(const UIString &str, UITypeID) const;

    // UISmartPointer interface
    static void Lock(UIBaseObject *obj) { if (obj) obj->Attach(nullptr); }
    static void Unlock(UIBaseObject *obj) { if (obj) obj->Detach(nullptr); }

    // Reconstruction diagnostics, no original counterpart: the UI objects alive in the process (constructed and not yet destroyed), for the "[perf]" probe
    static long GetLiveObjectCount();

    // Reconstruction diagnostics, no original counterpart: with SWG_UI_CENSUS=1 in the environment at the start every UI object is also kept in a registry
    // (a set of pointers, the constructor adds, the destructor removes), so a census can tell which of the live objects hang in the tree of the root page and which
    // are detached (a page duplicated for a window that nobody destroys).  Without the variable the registry stays empty and costs one test of a static flag.
    struct LiveObjectCensus
    {
        long registered = 0;                                   // objects in the registry
        long inTree = 0;                                       // ... whose top-most ancestor is `root`
        long detached = 0;                                     // ... whose top-most ancestor is another object
        long detachedTops = 0;                                 // the distinct top-most ancestors of the detached objects
        std::vector<std::pair<std::string, long> > groups;     // "/<page>/<page>" (in the tree) or "detached <type> <name>": objects, largest first
    };
    static bool IsLiveObjectRegistryEnabled();
    static void GetLiveObjectCensus(const UIBaseObject *root, LiveObjectCensus &census, size_t maximumGroups);

    // New code, no original counterpart ([ClientImprovements] smoothPlay): the sorted property name lists of GetLinkPropertyNames
    // GetPropertyNames (the lists Link and CopyPropertiesFrom walk) come from a small cache of the lists the thread sorted before, for the same
    // input -- the same answer, exactly (UIBaseObject.cpp).  Off (the default): every list is sorted, as in the original.
    static void SetFastPropertyNames(bool enabled);
    static bool GetFastPropertyNames();

protected:
    virtual ~UIBaseObject();
    UIBaseObject(const UIBaseObject &);

    template <typename T> bool AttachMember(T *&member, T *newObject)
    {
        if (newObject == member)
            return false;
        if (newObject)
            newObject->Attach(this);
        if (member)
            member->Detach(this);
        member = newObject;
        return true;
    }

private:
    UIBaseObject &operator=(const UIBaseObject &);

    unsigned short mReferences;       // +4
    UINarrowString mName;             // +8
    UIBaseObject *mParent;            // +0x14
    UIPropertyNameMap *mProperties;   // +0x18
};

#endif
