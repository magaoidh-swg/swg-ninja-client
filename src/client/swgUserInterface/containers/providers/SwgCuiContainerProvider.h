// SwgCuiContainerProvider.h -- the base of the object lists that feed the container pages (inventory, datapad, trade windows, point of interest lists ...).
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CONTAINERS_PROVIDERS_SWGCUICONTAINERPROVIDER_H
#define SWG_CLIENT_SWGUSERINTERFACE_CONTAINERS_PROVIDERS_SWGCUICONTAINERPROVIDER_H

#include "Watcher.h"

#include <string>
#include <vector>

class ClientObject;
class CuiDragInfo;
class SwgCuiContainerProviderFilter;

class SwgCuiContainerProvider
{
public:
    typedef SwgCuiContainerProviderFilter Filter;
    typedef Watcher<ClientObject> ObjectWatcher;
    typedef std::vector<ObjectWatcher> ObjectWatcherVector;
    typedef std::vector<int> IntVector;

    SwgCuiContainerProvider();
    virtual ~SwgCuiContainerProvider() = 0;

    bool isContentDirty() const { return m_contentDirty; }
    void setContentDirty(bool dirty) { m_contentDirty = dirty; }
    bool isProviderDirty() const { return m_providerDirty; }
    void setProviderDirty(bool dirty) { m_providerDirty = dirty; }
    const Filter *getFilter() const { return m_filter; }
    void setFilter(Filter *filter) { m_filter = filter; }

    virtual void getObjectVector(ObjectWatcherVector &objects) = 0;                              // [0]
    virtual ClientObject *getContainerObject();
    virtual const ClientObject *getContainerObject() const;
    virtual const std::string &getSlotName() const;
    virtual void setContainerObject(ClientObject *containerObject, const std::string &slotName);
    virtual void setObjectSorting(const IntVector &sortedIndices);
    virtual void onOpeningAndClosing(bool opening);
    virtual bool handleDragOver(const CuiDragInfo &cdinfo, bool &ok);
    virtual bool handleDrop(const CuiDragInfo &cdinfo);
    virtual bool handleDragStart(const CuiDragInfo &cdinfo);
    virtual int getTotalVolume() const;
    virtual int getCurrentVolume() const;
    virtual int getTotalVolumeLimitedByParents() const;
    virtual void applyStates();

private:
    SwgCuiContainerProvider(const SwgCuiContainerProvider &);
    SwgCuiContainerProvider &operator=(const SwgCuiContainerProvider &);

    bool m_contentDirty;     // +4
    bool m_providerDirty;    // +5
    Filter *m_filter;        // +8
};

#endif
