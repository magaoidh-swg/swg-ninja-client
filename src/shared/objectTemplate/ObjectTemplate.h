// ObjectTemplate.h -- base class of every object template (and of the template "struct" sub-objects).
//
// Original class:
//   ctor (DataResource(name), m_baseData = 0, records "ObjectTemplate_Constructor: %s"
//     in a crash-report buffer), dtor (releases m_baseData then ~DataResource), addReference
//     (base->addReference then DataResource::addReference), releaseReference (base->releaseReference then
//     DataResource::releaseReference), release (-> DataResourceList<ObjectTemplate>::release),
//     createObject (operator new(0xa0) + Object ctor), asServerObjectTemplate
//     (return 0), asSharedObjectTemplate (return 0), preLoad (empty),
//     postLoad (empty), loadFromIff (records "ObjectTemplate_Iff: %s", then preLoad(); load(iff);
//     postLoad() through vtable slots 12/13/14).
//   vtable: [0] dtor/purecall [1] addReference [2] releaseReference [3] preloadAssets [4] garbageCollect
//     [5] release [6] createObject [7] asServerObjectTemplate [8] asServerObjectTemplate const [9] asSharedObjectTemplate
//     [10] asSharedObjectTemplate const [11] getId [12] preLoad [13] load [14] postLoad.
//   Layout (x86): +0 vptr, +4..0x13 PersistentCrcString, +0x14 refCount, +0x18 m_baseData; sizeof = 0x1c.
#ifndef SWG_SHARED_OBJECTTEMPLATE_H
#define SWG_SHARED_OBJECTTEMPLATE_H

#include "DataResource.h"
#include "DataResourceList.h"
#include "Iff.h"
#include <string>

class Object;                       // sharedObject (which depends on this library) -- forward declaration only
class ServerObjectTemplate;         // never instantiated by the client
class SharedObjectTemplate;

class ObjectTemplate : public DataResource
{
public:
    explicit ObjectTemplate(const std::string &filename);
    virtual ~ObjectTemplate();

    virtual ServerObjectTemplate *asServerObjectTemplate();
    virtual ServerObjectTemplate const *asServerObjectTemplate() const;
    virtual SharedObjectTemplate *asSharedObjectTemplate();
    virtual SharedObjectTemplate const *asSharedObjectTemplate() const;

    // `new Object(this, NetworkId::cms_invalid)` (operator new(0xa0) + Object::Object), the createObject of every template that has no
    // override of its own.  The Object class lives in sharedObject, which depends on this library: SetupSharedObjectCore::install hands over the
    // factory (setDefaultObjectFactory); without it the call logs UNIMPLEMENTED and returns 0.
    typedef Object *(*DefaultObjectFactory)(const ObjectTemplate *objectTemplate);
    static void setDefaultObjectFactory(DefaultObjectFactory factory);
    virtual Object *createObject() const;

    static Object *createObject(const char *fileName);              // fetch, createObject, releaseReference

    // The two crash-report text buffers of 520 bytes ("ObjectTemplate_Constructor: ...", "ObjectTemplate_Iff: ...").
    // SetupSharedObject::install step clears them and registers them with CrashReportInformation::addDynamicText; the exit chain entry
    // "ObjectTemplate" removes both again.
    static char *getConstructorCrashBuffer();
    static char *getLoadFromIffCrashBuffer();

    virtual Tag getId() const = 0;
    virtual void addReference() const;
    virtual void releaseReference() const;

    void loadFromIff(Iff &iff);
    const ObjectTemplate *getBaseTemplate() const { return m_baseData; }
    bool derivesFrom(const std::string &potentialAncestorName) const;

protected:
    virtual void release() const;
    virtual void preLoad();
    virtual void load(Iff &iff) = 0;                                // slot 13
    virtual void postLoad();

    // Replace the base template with a freshly fetched reference (the DERV handling that every generated load()
    // performs inline in the original): if the same template is returned the extra reference is
    // dropped, otherwise the old base is released.
    void setBaseTemplateFromFetch(const ObjectTemplate *base);

    const ObjectTemplate *m_baseData;                               // +0x18

private:
    ObjectTemplate(const ObjectTemplate &);
    ObjectTemplate &operator=(const ObjectTemplate &);
};

#endif
