// ObjectTemplateList.cpp -- see ObjectTemplateList.h.
#include "ObjectTemplateList.h"
#include "FrameStutter.h"
#include "Log.h"

namespace
{
    CrcStringTable g_crcStringTable;       // ms_crcStringTable
    bool g_logFetch = false;
    bool g_logLoadedObjectTemplates = false;
    typedef DataResourceList<ObjectTemplate> OTDataResourceList;
}

void ObjectTemplateList::install(bool loadObjectTemplateCrcStringTable)
{
    OTDataResourceList::install();
    if (loadObjectTemplateCrcStringTable)
        g_crcStringTable.load("misc/object_template_crc_string_table.iff");
}

void ObjectTemplateList::remove()
{
    OTDataResourceList::remove();
}

void ObjectTemplateList::registerTemplate(Tag id, CreateDataResourceFunc f) { OTDataResourceList::registerTemplate(id, f); }
ObjectTemplateList::CreateDataResourceFunc ObjectTemplateList::assignBinding(Tag id, CreateDataResourceFunc f) { return OTDataResourceList::assignBinding(id, f); }
ObjectTemplateList::CreateDataResourceFunc ObjectTemplateList::removeBinding(Tag id) { return OTDataResourceList::removeBinding(id); }

const ObjectTemplate *ObjectTemplateList::fetch(const std::string &filename)
{
    if (g_logFetch) Log::write("[fetch] ObjectTemplateList::fetch: %s", filename.c_str());
    FrameStutter::Scope stutterScope("objectTemplate");          // diagnostics: object template fetches (and loads) of a long frame
    return OTDataResourceList::fetch(filename);
}

const ObjectTemplate *ObjectTemplateList::fetch(const char *filename)
{
    if (!filename) return 0;
    return fetch(std::string(filename));
}

// ConstCharCrcString name = lookUp(crc); an empty result cannot be opened and yields 0
const ObjectTemplate *ObjectTemplateList::fetch(uint32_t crc)
{
    const ConstCharCrcString name = lookUp(crc);
    if (name.isEmpty()) return 0;
    return fetch(name.text);
}

Object *ObjectTemplateList::createObject(const std::string &fileName)
{
    const ObjectTemplate *t = fetch(fileName);
    if (!t) return 0;
    Object *o = t->createObject();
    t->releaseReference();
    return o;
}

void ObjectTemplateList::release(const ObjectTemplate &dataResource) { OTDataResourceList::release(dataResource); }
bool ObjectTemplateList::isLoaded(const std::string &fileName) { return OTDataResourceList::isLoaded(fileName); }
void ObjectTemplateList::garbageCollect() { OTDataResourceList::garbageCollect(); }

void ObjectTemplateList::loadCrcStringTable(const char *fileName) { g_crcStringTable.load(fileName); }

ObjectTemplateList::ConstCharCrcString ObjectTemplateList::lookUp(const char *string)
{
    ConstCharCrcString result = g_crcStringTable.lookUp(string);
    if (result.isEmpty())
        Log::write("WARNING: ObjectTemplateList::lookUp objectTemplate %s not found in table", string ? string : "<null>");
    return result;
}

ObjectTemplateList::ConstCharCrcString ObjectTemplateList::lookUp(uint32_t crc) { return g_crcStringTable.lookUp(crc); }

void ObjectTemplateList::getAllTemplateNamesFromCrcStringTable(std::vector<const char *> &out) { g_crcStringTable.getAllStrings(out); }
const CrcStringTable &ObjectTemplateList::getCrcStringTable() { return g_crcStringTable; }
void ObjectTemplateList::setLogFetch(bool enable) { g_logFetch = enable; }
void ObjectTemplateList::setLogLoadedObjectTemplates(bool enable) { g_logLoadedObjectTemplates = enable; }
size_t ObjectTemplateList::getLoadedCount() { return OTDataResourceList::loadedCount(); }
std::vector<std::string> ObjectTemplateList::getLoadedNames() { return OTDataResourceList::loadedNames(); }
