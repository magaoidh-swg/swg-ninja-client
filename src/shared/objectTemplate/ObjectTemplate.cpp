// ObjectTemplate.cpp -- see ObjectTemplate.h.
#include "ObjectTemplate.h"
#include "ObjectTemplateList.h"
#include "ObjectTemplateSupport.h"
#include <cstdio>
#include <cstring>

namespace
{
    // The binary keeps two static crash-report buffers of 520 bytes ("ObjectTemplate_Constructor: %s", "ObjectTemplate_Iff: %s"
    // format strings, each ending in a newline), written with a bounded vsprintf (size 519)
    // and a terminating zero at index 519.  SetupSharedObject::install registers them with
    // CrashReportInformation::addDynamicText; the registration is made by SetupSharedObjectCore (this library does not link sharedDebug).
    char g_crashInfoConstructor[520];
    char g_crashInfoLoadFromIff[520];
}

char *ObjectTemplate::getConstructorCrashBuffer() { return g_crashInfoConstructor; }
char *ObjectTemplate::getLoadFromIffCrashBuffer() { return g_crashInfoLoadFromIff; }

ObjectTemplate::ObjectTemplate(const std::string &filename)
: DataResource(filename.c_str()),
  m_baseData(0)
{
    // The original writes with the CRT _vsnprintf: at most 519 characters, no terminator when the text fills them; the zero at index 519 ends it.  snprintf with
    // room for 520 bytes keeps the same 519 characters and puts its terminator at the same place.  "<NULL>" when the name is empty.
    std::snprintf(g_crashInfoConstructor, 520, "ObjectTemplate_Constructor: %s\n", filename.empty() ? "<NULL>" : filename.c_str());
    g_crashInfoConstructor[519] = 0;
}

ObjectTemplate::~ObjectTemplate()
{
    if (m_baseData)
    {
        m_baseData->releaseReference();
        m_baseData = 0;
    }
}

ServerObjectTemplate *ObjectTemplate::asServerObjectTemplate() { return 0; }
ServerObjectTemplate const *ObjectTemplate::asServerObjectTemplate() const { return 0; }
SharedObjectTemplate *ObjectTemplate::asSharedObjectTemplate() { return 0; }
SharedObjectTemplate const *ObjectTemplate::asSharedObjectTemplate() const { return 0; }

namespace
{
    ObjectTemplate::DefaultObjectFactory s_defaultObjectFactory = 0;
}

void ObjectTemplate::setDefaultObjectFactory(DefaultObjectFactory factory)
{
    s_defaultObjectFactory = factory;
}

// constructs `new Object(this, NetworkId::cms_invalid)` (0xa0 byte Object, ctor) through the factory sharedObject installs
Object *ObjectTemplate::createObject() const
{
    if (!s_defaultObjectFactory)
    {
        ObjectTemplateSupport::reportUnimplemented("ObjectTemplate::createObject: no default object factory installed (SetupSharedObjectCore::install)");
        return 0;
    }
    return s_defaultObjectFactory(this);
}

Object *ObjectTemplate::createObject(const char *fileName)
{
    const ObjectTemplate *t = ObjectTemplateList::fetch(fileName);
    if (!t) return 0;
    Object *o = t->createObject();
    t->releaseReference();
    return o;
}

void ObjectTemplate::addReference() const
{
    if (m_baseData)
        m_baseData->addReference();
    DataResource::addReference();
}

void ObjectTemplate::releaseReference() const
{
    if (m_baseData)
        m_baseData->releaseReference();
    DataResource::releaseReference();
}

void ObjectTemplate::release() const
{
    ObjectTemplateList::release(*this);
}

void ObjectTemplate::loadFromIff(Iff &iff)
{
    // The original prints the Iff's file name (Iff::m_fileName), "<NULL>" when it is NULL or empty.  This library's Iff
    // (src/shared/file) keeps no file name; ObjectTemplateList opens the Iff by the template's own name, so that name is printed.
    const char *const name = getName();
    std::snprintf(g_crashInfoLoadFromIff, 520, "ObjectTemplate_Iff: %s\n", (name && *name) ? name : "<NULL>");   // the same bounded write as the constructor's
    g_crashInfoLoadFromIff[519] = 0;
    preLoad();
    load(iff);
    postLoad();
}

void ObjectTemplate::preLoad() {}
void ObjectTemplate::postLoad() {}

// Inline DERV tail of every load(): if (m_baseData == base && base) base->releaseReference(); else { release old; set }
void ObjectTemplate::setBaseTemplateFromFetch(const ObjectTemplate *base)
{
    if (m_baseData == base && base != 0)
        base->releaseReference();
    else
    {
        if (m_baseData)
            m_baseData->releaseReference();
        m_baseData = base;
    }
}

bool ObjectTemplate::derivesFrom(const std::string &potentialAncestorName) const
{
    if (std::strcmp(getName(), ObjectTemplateSupport::normalizeCrcString(potentialAncestorName.c_str()).c_str()) == 0)
        return true;
    if (m_baseData)
        return m_baseData->derivesFrom(potentialAncestorName);
    return false;
}
