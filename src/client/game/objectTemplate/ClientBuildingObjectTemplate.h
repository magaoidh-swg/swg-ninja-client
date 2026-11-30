// ClientBuildingObjectTemplate.h -- the client object template of buildings.  Hand written from on (it was generated with only
// createObject before); no longer writes this file.
//
#ifndef SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTBUILDINGOBJECTTEMPLATE_H
#define SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTBUILDINGOBJECTTEMPLATE_H

#include "SharedBuildingObjectTemplate.h"

class ClientInteriorPreloadManager;
class InteriorLayoutReaderWriter;

class ClientBuildingObjectTemplate : public SharedBuildingObjectTemplate
{
public:
    explicit ClientBuildingObjectTemplate(const std::string &filename);
    virtual ~ClientBuildingObjectTemplate();
    static void install(bool allowDefaultTemplateParams = false);
    virtual Object *createObject() const;
    static ObjectTemplate *create(const std::string &filename);
    static bool getAllowDefaultTemplateParams();          // the flag install() stored (the original keeps it in a global that the Shared template accessors read)
    static const unsigned originalTemplateSize = 0x450;

    virtual void preloadAssets() const;                   // SharedObjectTemplate::preloadAssets, then the PreloadManager when there is none
    virtual void garbageCollect() const;                  // SharedObjectTemplate::garbageCollect, then the PreloadManager is deleted
    const InteriorLayoutReaderWriter *getInteriorLayout() const;
    void applyInteriorLayout(Object &buildingObject) const;

    // binds CreatureBuildingExternals::buildingAddInteriorLayout (BuildingObject::addToWorld(template, building)) to applyInteriorLayout of the
    // building's own template; called by install()
    static void bindBuildingHooks();

protected:
    virtual void postLoad();

private:
    ClientBuildingObjectTemplate(const ClientBuildingObjectTemplate &);
    ClientBuildingObjectTemplate &operator=(const ClientBuildingObjectTemplate &);

    InteriorLayoutReaderWriter *m_interiorLayoutReader;          // +0x448
    mutable ClientInteriorPreloadManager *m_preloadManager;      // +0x44c
};

#endif
