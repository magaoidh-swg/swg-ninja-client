// SwgCuiContainerProviderDefault.h -- the provider of a container object (the inventory, a backpack, the datapad ...) or of one slot of an object.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CONTAINERS_PROVIDERS_SWGCUICONTAINERPROVIDERDEFAULT_H
#define SWG_CLIENT_SWGUSERINTERFACE_CONTAINERS_PROVIDERS_SWGCUICONTAINERPROVIDERDEFAULT_H

#include "SwgCuiContainerProvider.h"

#include <set>
#include <string>
#include <utility>

class CachedNetworkId;
class ClientObject;
namespace MessageDispatch { class Callback; }

class SwgCuiContainerProviderDefault : public SwgCuiContainerProvider
{
public:
    typedef std::pair<ClientObject *, ClientObject *> ContainerMsg;

    enum SoundType
    {
        ST_none = 0,
        ST_default = 1,
        ST_data = 2
    };

    SwgCuiContainerProviderDefault();
    virtual ~SwgCuiContainerProviderDefault();

    void onAddedToContainer(const ContainerMsg &msg);
    void onRemovedFromContainer(const ContainerMsg &msg);

    virtual void getObjectVector(ObjectWatcherVector &objects);
    virtual ClientObject *getContainerObject();
    virtual const ClientObject *getContainerObject() const;
    ClientObject *getContainerSecondaryObject();
    const ClientObject *getContainerSecondaryObject() const;
    virtual const std::string &getSlotName() const;
    virtual void setContainerObject(ClientObject *containerObject, const std::string &slotName);
    virtual void setObjectSorting(const IntVector &sortedIndices);
    virtual void onOpeningAndClosing(bool opening);
    virtual int getTotalVolume() const;
    virtual int getCurrentVolume() const;
    virtual int getTotalVolumeLimitedByParents() const;
    // the player's inventory writes its object order to CuiInventoryState.  Non-virtual in this build: a virtual applyStates call on a
    // Default provider reaches the base's empty slot 14, exactly as in the original.
    void applyInventoryStates();

    void playAppropriateSound(bool opening);
    void updateObjectVector();
    SoundType getSoundType() const { return m_soundType; }

private:
    typedef std::set<const ClientObject *> ObjectSet;

    bool populateFromContainer(const ClientObject &containerObject, const ObjectSet &currentObjSet, ObjectSet &actualObjSet);
    void getObjectVectorFromSlot(ObjectWatcherVector &objects);
    void checkReleaseContainerOpenReference();

    CachedNetworkId *m_containerId;             // +0xC
    CachedNetworkId *m_containerSecondaryId;    // +0x10
    std::string m_slotName;                     // +0x14
    ObjectWatcherVector *m_objects;             // +0x20
    MessageDispatch::Callback *m_callback;      // +0x24
    SoundType m_soundType;                      // +0x28
};

#endif
