// SwgCuiContainerProviderPoi.h -- the provider of the points of interest (CuiPoiManager's waypoints) for the point of interest list of the planetary map / datapad.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CONTAINERS_PROVIDERS_SWGCUICONTAINERPROVIDERPOI_H
#define SWG_CLIENT_SWGUSERINTERFACE_CONTAINERS_PROVIDERS_SWGCUICONTAINERPROVIDERPOI_H

#include "SwgCuiContainerProvider.h"

#include <string>

class SwgCuiContainerProviderPoi : public SwgCuiContainerProvider
{
public:
    SwgCuiContainerProviderPoi();
    virtual ~SwgCuiContainerProviderPoi();

    virtual void getObjectVector(ObjectWatcherVector &objects);
    virtual void setObjectSorting(const IntVector &sortedIndices);

private:
    bool populateFromData();
    void updateObjectVector();

    ObjectWatcherVector *m_objects;   // +0xC
    std::string m_sceneId;            // +0x10
};

#endif
