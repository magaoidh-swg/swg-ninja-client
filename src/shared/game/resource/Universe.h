// Universe.h -- sharedGame Universe: the process-wide registry of ResourceClassObjects (name -> class, tree root).
//
#ifndef SWG_SHARED_GAME_RESOURCE_UNIVERSE_H
#define SWG_SHARED_GAME_RESOURCE_UNIVERSE_H

#include <map>
#include <string>

class ResourceClassObject;

class Universe
{
public:
    // slot 0 / slot 1 / slot 2 of the original vtable, in this order
    virtual void resourceClassTreeLoaded(const std::map<int, ResourceClassObject *> &resourceClasses) = 0;
    virtual ResourceClassObject *makeResourceClassObject() = 0;
    virtual ~Universe();

    static void installDerived(Universe *derivedInstance);
    static void remove();
    static bool isInstalled() { return ms_installed; }
    static Universe &getInstance();                                         // never null after installDerived (original: raw)

    ResourceClassObject *getResourceClassByName(const std::string &name) const;
    void registerResourceClassObject(ResourceClassObject &resourceClass);
    bool derivesFromResource(const std::string &base, const std::string &leaf) const;
    ResourceClassObject *getResourceTreeRoot() const { return m_resourceTreeRoot; }

    // reconstruction additions (testing / tools): number of registered classes
    size_t getResourceClassCount() const { return m_resourceClassNameMap->size(); }

protected:
    Universe();

private:
    typedef std::map<std::string, ResourceClassObject *> ResourceClassNameMap;

    ResourceClassNameMap *m_resourceClassNameMap;                           // +0x04
    ResourceClassObject *m_resourceTreeRoot;                                // +0x08

    static Universe *ms_theInstance;
    static bool ms_installed;

    Universe(const Universe &);
    Universe &operator=(const Universe &);
};

#endif
