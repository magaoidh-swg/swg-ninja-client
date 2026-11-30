// VolumeContainer.h -- a container limited by the summed volume of its contents (chests, bags, inventories).
//
#ifndef SWG_SHARED_OBJECT_VOLUMECONTAINER_H
#define SWG_SHARED_OBJECT_VOLUMECONTAINER_H

#include "Container.h"

class VolumeContainmentProperty;

class VolumeContainer : public Container
{
public:
    static PropertyId getClassPropertyId();

    enum { VL_NoVolumeLimit = -1 };

    VolumeContainer(Object &owner, int totalVolume);
    virtual ~VolumeContainer();

    bool add(Object &item, ContainerErrorCode &error, bool allowOverloaded = false);
    bool checkVolume(int addedVolume) const;
    int getCurrentVolume() const { return m_currentVolume; }
    int getTotalVolume() const { return m_totalVolume; }
    int getTotalVolumeLimitedByParents() const;
    virtual bool mayAdd(const Object &item, ContainerErrorCode &error) const;
    int recalculateVolume();
    virtual bool remove(Object &item, ContainerErrorCode &error);
    virtual bool remove(ContainerIterator &pos, ContainerErrorCode &error);

    // persistence interface (do not call directly)
    virtual int depersistContents(const Object &item);
    virtual bool internalItemRemoved(const Object &item);

    int debugDoNotUseSetCapacity(int newValue);

private:
    bool checkVolume(const VolumeContainmentProperty &item) const;
    bool internalRemove(const Object &item, const VolumeContainmentProperty *itemProp = nullptr);
    void insertNewItem(const Object &item, const VolumeContainmentProperty *itemProp = nullptr);
    void childVolumeChanged(int volume, bool updateParent);

    VolumeContainer();
    VolumeContainer(const VolumeContainer &);
    VolumeContainer &operator=(const VolumeContainer &);

    int m_currentVolume;   // +0x20
    int m_totalVolume;     // +0x24
};

#endif
