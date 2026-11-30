// ObjectTemplateList.h -- the global registry/loader of ObjectTemplates (static class).
//
// WHAT THE ORIGINAL'S FUNCTIONS DO
//   ObjectTemplateList::install(bool loadObjectTemplateCrcStringTable): InstallTimer("ObjectTemplateList::install"),
//            DataResourceList<ObjectTemplate>::install (first call allocates ms_bindings/ms_loaded), if the flag is set
//            ms_crcStringTable.load("misc/object_template_crc_string_table.iff"), registers the debug flags
//            SharedObject/ObjectTemplateList "logLoadedObjectTemplates" (callback) and "logFetch".
//   registerTemplate, assignBinding, removeBinding: see DataResourceList.h
//   fetch(uint32 crc): fetch(lookUp(crc))
//   fetch(const char*), fetch(const std::string&), fetch(CrcString&), release(const ObjectTemplate&): see DataResourceList.h
//   lookUp(const char*): ms_crcStringTable.lookUp(name); WARNING "ObjectTemplateList::lookUp objectTemplate %s
//            not found in table" when the result is empty
//   lookUp(uint32): ms_crcStringTable.lookUp(crc)
//   The statics are ms_crcStringTable, ms_logFetch and ms_logLoadedObjectTemplates.
//   Differences: the VFS is injected through ObjectTemplateSupport::setFileOpener instead of the global TreeFile.
#ifndef SWG_SHARED_OBJECTTEMPLATELIST_H
#define SWG_SHARED_OBJECTTEMPLATELIST_H

#include "CrcStringTable.h"
#include "ObjectTemplate.h"
#include <string>
#include <vector>

class ObjectTemplateList
{
public:
    typedef DataResourceList<ObjectTemplate>::CreateDataResourceFunc CreateDataResourceFunc;
    typedef CrcStringTable::ConstCharCrcString ConstCharCrcString;

    static void install(bool loadObjectTemplateCrcStringTable = true);
    static void remove();

    static void registerTemplate(Tag id, CreateDataResourceFunc createFunc);
    static CreateDataResourceFunc assignBinding(Tag id, CreateDataResourceFunc f);
    static CreateDataResourceFunc removeBinding(Tag id);

    static const ObjectTemplate *fetch(const std::string &filename);
    static const ObjectTemplate *fetch(const char *filename);
    static const ObjectTemplate *fetch(uint32_t crc);
    static Object *createObject(const std::string &fileName);
    static void release(const ObjectTemplate &dataResource);
    static bool isLoaded(const std::string &fileName);
    static void garbageCollect();

    static void loadCrcStringTable(const char *fileName);                   // ms_crcStringTable.load
    static ConstCharCrcString lookUp(const char *string);
    static ConstCharCrcString lookUp(uint32_t crc);
    static void getAllTemplateNamesFromCrcStringTable(std::vector<const char *> &out);
    static const CrcStringTable &getCrcStringTable();

    static void setLogFetch(bool enable);                                    // debug flag "logFetch"
    static void setLogLoadedObjectTemplates(bool enable);                    // debug flag "logLoadedObjectTemplates"
    static size_t getLoadedCount();
    static std::vector<std::string> getLoadedNames();
};

#endif
