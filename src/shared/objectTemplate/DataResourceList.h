// DataResourceList.h -- per-resource-type registry of creation bindings (Tag -> factory) and of loaded resources.
//
// WHAT THE ORIGINAL'S FUNCTIONS DO (instantiation DataResourceList<ObjectTemplate>, statics ms_bindings, ms_loaded)
//   install  : allocates both maps and registers "DataResourceList::remove" with the ExitChain (there is also a lazy
//                                                  form of the same allocation)
//   registerTemplate(Tag, createFunc)  : map[tag] = func (a duplicate tag builds a printable tag string
//                                                  for a diagnostic, then overwrites)
//   assignBinding(Tag, createFunc)  : returns the previous func (0 if none), stores the new one
//   removeBinding(Tag)  : returns the previous func, erases the entry
//   release(resource)  : if ms_loaded && refCount==0: erase by name, delete resource
//   fetch(crc), fetch(const char*), fetch(const std::string&), fetch(CrcString&)
//     all four: normalise name -> look in ms_loaded (hit: ++ref, return) -> open file as Iff (fail: return 0) ->
//     tag = first block name -> binding lookup (missing: diagnostic, return 0) -> create(name) -> loadFromIff(iff)
//     -> addReference() -> insert into ms_loaded -> return.
//   Differences from the original: files come from ObjectTemplateSupport::openFile; exceptions thrown while
//   loading are caught, recorded as load problems and the half-built resource is discarded (the original would crash).
#ifndef SWG_SHARED_DATARESOURCELIST_H
#define SWG_SHARED_DATARESOURCELIST_H

#include "DataResource.h"
#include "Iff.h"
#include "ObjectTemplateSupport.h"
#include <cstdio>
#include <map>
#include <string>
#include <vector>

template <class T>
class DataResourceList
{
public:
    typedef T *(*CreateDataResourceFunc)(const std::string &filename);
    typedef std::map<Tag, CreateDataResourceFunc> CreateDataResourceMap;
    typedef std::map<std::string, T *> LoadedDataResourceMap;

    static void install() { /* maps are function-local statics; nothing to allocate */ }
    static void remove()
    {
        loaded().clear();
        bindings().clear();
    }

    static void registerTemplate(Tag id, CreateDataResourceFunc createFunc)
    {
        CreateDataResourceMap &b = bindings();
        if (b.find(id) != b.end())
            std::fprintf(stderr, "DataResourceList::registerTemplate: tag %s registered twice, replacing\n", tagToString(id).c_str());
        b[id] = createFunc;
    }
    static CreateDataResourceFunc assignBinding(Tag id, CreateDataResourceFunc createFunc)
    {
        CreateDataResourceMap &b = bindings();
        typename CreateDataResourceMap::iterator it = b.find(id);
        CreateDataResourceFunc previous = (it == b.end()) ? 0 : it->second;
        b[id] = createFunc;
        return previous;
    }
    static CreateDataResourceFunc removeBinding(Tag id)
    {
        CreateDataResourceMap &b = bindings();
        typename CreateDataResourceMap::iterator it = b.find(id);
        if (it == b.end()) return 0;
        CreateDataResourceFunc previous = it->second;
        b.erase(it);
        return previous;
    }
    static CreateDataResourceFunc findBinding(Tag id)
    {
        CreateDataResourceMap &b = bindings();
        typename CreateDataResourceMap::iterator it = b.find(id);
        return it == b.end() ? 0 : it->second;
    }

    // name variants share this body
    static const T *fetch(const std::string &filename)
    {
        const std::string name = ObjectTemplateSupport::normalizeCrcString(filename.c_str());
        typename LoadedDataResourceMap::iterator it = loaded().find(name);
        if (it != loaded().end())
        {
            it->second->addReference();
            return it->second;
        }

        std::vector<uint8_t> bytes;
        if (name.empty() || !ObjectTemplateSupport::openFile(name, bytes))
            return 0;

        T *resource = 0;
        try
        {
            Iff iff(bytes);
            if (!iff.isIff()) { ObjectTemplateSupport::reportLoadProblem(name + ": not an IFF"); return 0; }
            const Tag tag = iff.getCurrentName();
            CreateDataResourceFunc create = findBinding(tag);
            if (!create)
            {
                ObjectTemplateSupport::reportLoadProblem(name + ": no template binding for tag " + tagToString(tag));
                return 0;
            }
            resource = create(name);
            if (!resource) return 0;
            resource->loadFromIff(iff);
        }
        catch (const std::exception &e)
        {
            ObjectTemplateSupport::reportLoadProblem(name + ": load failed: " + e.what());
            delete resource;
            return 0;
        }
        resource->addReference();
        loaded()[name] = resource;
        return resource;
    }
    static const T *fetch(const char *filename) { return filename ? fetch(std::string(filename)) : 0; }

    static void release(const T &resource)
    {
        if (resource.getReferenceCount() != 0) return;
        typename LoadedDataResourceMap::iterator it = loaded().find(resource.getName());
        if (it == loaded().end()) return;
        T *doomed = it->second;
        loaded().erase(it);
        delete doomed;
    }

    static bool isLoaded(const std::string &filename)
    {
        return loaded().find(ObjectTemplateSupport::normalizeCrcString(filename.c_str())) != loaded().end();
    }
    static size_t loadedCount() { return loaded().size(); }
    static std::vector<std::string> loadedNames()
    {
        std::vector<std::string> v;
        for (typename LoadedDataResourceMap::const_iterator i = loaded().begin(); i != loaded().end(); ++i) v.push_back(i->first);
        return v;
    }
    static void garbageCollect()
    {
        for (typename LoadedDataResourceMap::iterator i = loaded().begin(); i != loaded().end(); ++i)
            i->second->garbageCollect();
    }

private:
    static CreateDataResourceMap &bindings() { static CreateDataResourceMap m; return m; }
    static LoadedDataResourceMap &loaded() { static LoadedDataResourceMap m; return m; }
};

#endif
