// SwgCuiContainerProviderFilter.h -- decides which objects a container provider lists.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CONTAINERS_PROVIDERS_SWGCUICONTAINERPROVIDERFILTER_H
#define SWG_CLIENT_SWGUSERINTERFACE_CONTAINERS_PROVIDERS_SWGCUICONTAINERPROVIDERFILTER_H

class ClientObject;

class SwgCuiContainerProviderFilter
{
public:
    virtual bool showObject(const ClientObject &obj) const = 0;   // [0]
    virtual ~SwgCuiContainerProviderFilter() {}                    // [1] body (pure virtual destructor with an empty body in the original)
};

#endif
