// Container.h -- abstract base of the slotted and volume containers (a Property that owns the list of contained object ids).
//
#ifndef SWG_SHARED_OBJECT_CONTAINER_H
#define SWG_SHARED_OBJECT_CONTAINER_H

#include "CachedNetworkId.h"
#include "Property.h"

#include <string>
#include <vector>

class Object;
class Container;

class ContainerIterator
{
    friend class Container;
public:
    ContainerIterator();
    ContainerIterator(Container &owner, const std::vector<CachedNetworkId>::iterator &iter);
    ~ContainerIterator();
    ContainerIterator(const ContainerIterator &rhs);
    ContainerIterator &operator=(const ContainerIterator &rhs);

    ContainerIterator operator++(int);
    ContainerIterator &operator++();
    CachedNetworkId &operator*();
    bool operator==(const ContainerIterator &rhs) const { return m_iterator == rhs.m_iterator; }
    bool operator!=(const ContainerIterator &rhs) const { return !(*this == rhs); }

private:
    std::vector<CachedNetworkId>::iterator m_iterator;
    Container *m_owner;
};

class ContainerConstIterator
{
    friend class Container;
public:
    ContainerConstIterator();
    ContainerConstIterator(const Container &owner, const std::vector<CachedNetworkId>::const_iterator &iter);
    ~ContainerConstIterator();
    ContainerConstIterator(const ContainerConstIterator &rhs);
    ContainerConstIterator &operator=(const ContainerConstIterator &rhs);

    ContainerConstIterator operator++(int);
    ContainerConstIterator &operator++();
    const CachedNetworkId &operator*() const;
    bool operator==(const ContainerConstIterator &rhs) const { return m_iterator == rhs.m_iterator; }
    bool operator!=(const ContainerConstIterator &rhs) const { return !(*this == rhs); }

private:
    std::vector<CachedNetworkId>::const_iterator m_iterator;
    const Container *m_owner;
};

class Container : public Property
{
public:
    typedef CachedNetworkId ContainedItem;
    typedef std::vector<CachedNetworkId> Contents;

    enum ContainerErrorCode
    {
        CEC_Success = 0,
        CEC_Unknown,
        CEC_AddSelf,
        CEC_Full,
        CEC_SlotOccupied,
        CEC_NoSlot,
        CEC_InvalidArrangement,
        CEC_WrongType,
        CEC_NoPermission,
        CEC_OutOfRange,
        CEC_NotFound,
        CEC_AlreadyIn,
        CEC_TooLarge,
        CEC_HouseItemLimit,   // 13: skipped by the binary (never stored)
        CEC_TooDeep
    };

    friend class ContainerIterator;
    friend class ContainerConstIterator;

    virtual ~Container();

    // Property slots 2 and 3: add / remove every content item that is exposed with the container
    virtual void addToWorld();
    virtual void removeFromWorld();

    virtual bool isContentItemObservedWith(const Object &item) const;
    virtual bool isContentItemExposedWith(const Object &item) const;
    virtual bool canContentsBeObservedWith() const;                     // false
    virtual void alter(float time);

    int getNumberOfItems() const { return m_numContents; }
    virtual bool mayAdd(const Object &item, ContainerErrorCode &reason) const = 0;   // pure, but Container::mayAdd is defined as the shared base check
    virtual bool remove(Object &item, ContainerErrorCode &reason) = 0;               // pure, but defined as the shared base implementation
    virtual bool remove(ContainerIterator &pos, ContainerErrorCode &reason) = 0;     // pure, but defined as the shared base implementation

    ContainerIterator begin();
    ContainerIterator end();
    ContainerConstIterator begin() const;
    ContainerConstIterator end() const;

    // persistence interface (do not call directly)
    virtual int depersistContents(const Object &item);
    virtual bool internalItemRemoved(const Object &item);

    bool hasChanged() const { return m_changed; }
    virtual void debugPrint(std::string &buffer) const;       // VolumeContainer has no override of its own

protected:
    Container(PropertyId propertyId, Object &owner);

    int addToContents(Object &item, ContainerErrorCode &error);
    void clearChanged() { m_changed = false; }
    int find(const NetworkId &item, ContainerErrorCode &error) const;
    const ContainedItem &getContents(int position) const;

private:
    bool internalRemoveItem(const Object &item);
    int insertNewItem(const ContainedItem &item);
    bool isItemContained(const NetworkId &item, ContainerErrorCode &error) const;

    bool m_changed;        // +0xc
    Contents m_contents;   // +0x10
    int m_numContents;     // +0x1c

    Container();
    Container(const Container &);
    Container &operator=(const Container &);
};

// the number of containers above the owner
int containerCheckDepth(const Container &container);

#endif
