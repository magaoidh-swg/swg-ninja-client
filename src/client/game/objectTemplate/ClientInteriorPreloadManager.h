// ClientInteriorPreloadManager.h -- the PreloadManager nested class of ClientBuildingObjectTemplate and ClientShipObjectTemplate.
//
// The original has two byte for byte identical copies: ClientBuildingObjectTemplate::PreloadManager and
// ClientShipObjectTemplate::PreloadManager; both are 0xc bytes (an STLport vector<ObjectTemplate const *>).
//   constructor(template): for every object template name of the template's interior layout (InteriorLayoutReaderWriter::getObjectTemplateNames)
//     warns, this build does not); every fetched template gets preloadAssets() (vtable slot 3, +0xc) and is kept in the list.
//   destructor: releaseReference() (vtable slot 2, +8) on every kept template, then the list is emptied.
// The original constructor reads the layout reader without a NULL test; a ship template without an interior layout file has a NULL reader and preloadAssets on it
// would fault in the original.  Here a NULL reader gives an empty list (the faulting case is not preserved).
#ifndef SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTINTERIORPRELOADMANAGER_H
#define SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTINTERIORPRELOADMANAGER_H

#include <vector>

class InteriorLayoutReaderWriter;
class ObjectTemplate;

class ClientInteriorPreloadManager
{
public:
    explicit ClientInteriorPreloadManager(InteriorLayoutReaderWriter *interiorLayoutReader);
    ~ClientInteriorPreloadManager();

    int getNumberOfPreloadedTemplates() const { return static_cast<int>(m_preloadObjectTemplateList.size()); }
    const ObjectTemplate *getPreloadedTemplate(int index) const { return m_preloadObjectTemplateList[static_cast<size_t>(index)]; }

private:
    ClientInteriorPreloadManager(const ClientInteriorPreloadManager &);
    ClientInteriorPreloadManager &operator=(const ClientInteriorPreloadManager &);

    std::vector<const ObjectTemplate *> m_preloadObjectTemplateList;
};

#endif
