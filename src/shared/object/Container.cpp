// Container.cpp -- see Container.h.
#include "Container.h"

#include "AlterResult.h"
#include "ConfigSharedObject.h"
#include "ContainedByProperty.h"
#include "Fatal.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "ObjectExternals.h"

#include <algorithm>
#include <cstdio>

// ======================================================================
// ContainerIterator
// ======================================================================

ContainerIterator::ContainerIterator() : m_iterator(), m_owner(nullptr) {}
ContainerIterator::ContainerIterator(Container &owner, const std::vector<CachedNetworkId>::iterator &iter) : m_iterator(iter), m_owner(&owner) {}
ContainerIterator::~ContainerIterator() { m_owner = nullptr; }
ContainerIterator::ContainerIterator(const ContainerIterator &rhs) : m_iterator(rhs.m_iterator), m_owner(rhs.m_owner) {}

ContainerIterator &ContainerIterator::operator=(const ContainerIterator &rhs)
{
    if (&rhs != this && !(rhs == *this))
    {
        m_iterator = rhs.m_iterator;
        m_owner = rhs.m_owner;
    }
    return *this;
}

// the original returns the element pointer without checking for the end
CachedNetworkId &ContainerIterator::operator*() { return *m_iterator; }

// step over to the next used slot; at the end it stays there
ContainerIterator &ContainerIterator::operator++()
{
    if (m_iterator != m_owner->m_contents.end())
    {
        ++m_iterator;
        while (m_iterator != m_owner->m_contents.end() && !m_iterator->getNetworkId().isValid())
            ++m_iterator;
    }
    return *this;
}

// the original steps first and returns the stepped copy
ContainerIterator ContainerIterator::operator++(int)
{
    ++(*this);
    return *this;
}

ContainerConstIterator::ContainerConstIterator() : m_iterator(), m_owner(nullptr) {}
ContainerConstIterator::ContainerConstIterator(const Container &owner, const std::vector<CachedNetworkId>::const_iterator &iter) : m_iterator(iter), m_owner(&owner) {}
ContainerConstIterator::~ContainerConstIterator() { m_owner = nullptr; }
ContainerConstIterator::ContainerConstIterator(const ContainerConstIterator &rhs) : m_iterator(rhs.m_iterator), m_owner(rhs.m_owner) {}

ContainerConstIterator &ContainerConstIterator::operator=(const ContainerConstIterator &rhs)
{
    if (&rhs != this && !(rhs == *this))
    {
        m_iterator = rhs.m_iterator;
        m_owner = rhs.m_owner;
    }
    return *this;
}

// At the end of the container the invalid id is answered.
const CachedNetworkId &ContainerConstIterator::operator*() const
{
    static const CachedNetworkId s_invalid;
    if (m_iterator == m_owner->m_contents.end())
        return s_invalid;
    return *m_iterator;
}

ContainerConstIterator &ContainerConstIterator::operator++()
{
    if (m_iterator != m_owner->m_contents.end())
    {
        ++m_iterator;
        while (m_iterator != m_owner->m_contents.end() && !m_iterator->getNetworkId().isValid())
            ++m_iterator;
    }
    return *this;
}

ContainerConstIterator ContainerConstIterator::operator++(int)
{
    ++(*this);
    return *this;
}

// ======================================================================
// Container
// ======================================================================

// how many containers sit above the owner (follows the contained-by chain until it ends)
int containerCheckDepth(const Container &container)
{
    int count = 0;
    const ContainedByProperty *parentCbp = container.getOwner().getContainedByProperty();
    if (!parentCbp)
        return 0;
    const Object *parentObject = parentCbp->getContainedBy();
    while (parentObject)
    {
        ++count;
        parentCbp = parentObject->getContainedByProperty();
        if (!parentCbp)
            return count;
        parentObject = parentCbp->getContainedBy();
    }
    return count;
}

Container::Container(PropertyId propertyId, Object &owner) : Property(propertyId, owner), m_changed(false), m_contents(), m_numContents(0) {}

// the container owns what it holds - every contained object leaves the alter scheduler and is deleted
Container::~Container()
{
    for (size_t i = 0; i < m_contents.size(); ++i)
    {
        if (m_contents[i].getNetworkId().isValid())
        {
            Object *const object = m_contents[i].getObject();
            if (object)
            {
                ObjectExternals::hooks().alterSchedulerRemoveObject(object);
                delete object;
            }
        }
    }
}

ContainerIterator Container::begin()
{
    ContainerIterator ret(*this, m_contents.begin());
    while (ret.m_iterator != m_contents.end() && !ret.m_iterator->getNetworkId().isValid())
        ++ret.m_iterator;
    return ret;
}

ContainerIterator Container::end() { return ContainerIterator(*this, m_contents.end()); }

ContainerConstIterator Container::begin() const
{
    ContainerConstIterator ret(*this, m_contents.begin());
    while (ret.m_iterator != m_contents.end() && !ret.m_iterator->getNetworkId().isValid())
        ++ret.m_iterator;
    return ret;
}

ContainerConstIterator Container::end() const { return ContainerConstIterator(*this, m_contents.end()); }

int Container::addToContents(Object &item, ContainerErrorCode &error)
{
    error = CEC_Success;
    if (!mayAdd(item, error))
        return -1;

    ContainedByProperty *const containedItem = item.getContainedByProperty();
    if (!containedItem)
        Fatal("Cannot add an item with no containedByProperty to a container.");
    if (containedItem->getContainedBy() && containedItem->getContainedBy() != &getOwner())
    {
        WarningStrictFatal("Cannot add an item [%s] to a container [%s] when it is already contained!", item.getNetworkId().getValueString().c_str(),
                           getOwner().getNetworkId().getValueString().c_str());
        error = CEC_AlreadyIn;
        return -1;
    }

    if (ConfigSharedObject::getContainerLoopChecking())
    {
        // only a container can introduce a loop
        if (item.getContainerProperty())
        {
            const ContainedByProperty *cbIter = getOwner().getContainedByProperty();
            if (cbIter)
            {
                NetworkId iterId = cbIter->getContainedByNetworkId();
                if (iterId.isValid())
                {
                    std::vector<NetworkId> checkVector;
                    checkVector.reserve(10);
                    checkVector.push_back(getOwner().getNetworkId());
                    for (int count = 0; iterId.isValid(); ++count)
                    {
                        if (count > ConfigSharedObject::getContainerMaxDepth())
                        {
                            Warning("Too deep a container heirarchy");
                            error = CEC_TooDeep;
                            return -1;
                        }
                        checkVector.push_back(iterId);
                        Object *const obj = cbIter->getContainedBy();
                        iterId = NetworkId();
                        if (obj)
                        {
                            cbIter = obj->getContainedByProperty();
                            if (cbIter)
                                iterId = cbIter->getContainedByNetworkId();
                        }
                    }
                    if (std::find(checkVector.begin(), checkVector.end(), item.getNetworkId()) != checkVector.end())
                    {
                        WarningStrictFatal("Adding item %s to %s would have introduced a container loop", item.getNetworkId().getValueString().c_str(),
                                           getOwner().getNetworkId().getValueString().c_str());
                        error = CEC_AlreadyIn;
                        return -1;
                    }
                }
            }
        }
    }

    if (containerCheckDepth(*this) > ConfigSharedObject::getContainerMaxDepth())
    {
        error = CEC_TooDeep;
        return -1;
    }

    if (isItemContained(item.getNetworkId(), error))
    {
        WarningStrictFatal("Cannot add an item [%s] to a container [%s] when it is already in it!  This shouldn't happen because the item's contained by "
                           "property says it is not in this container, but it is in the container's internal list.",
                           item.getNetworkId().getValueString().c_str(), getOwner().getNetworkId().getValueString().c_str());
        error = CEC_AlreadyIn;
        return -1;
    }

    const CachedNetworkId id(item);
    containedItem->setContainedBy(getOwner().getNetworkId(), true);
    const int retval = insertNewItem(id);
    if (retval == -1)
        error = CEC_Unknown;
    return retval;
}

// reuse the first free slot, else append
int Container::insertNewItem(const ContainedItem &id)
{
    ContainerErrorCode tmp = CEC_Success;
    if (isItemContained(id.getNetworkId(), tmp))
        return -1;

    if (id.getNetworkId() == getOwner().getNetworkId())
    {
        WarningStrictFatal("Tried to add an item %s to itself!\n", id.getNetworkId().getValueString().c_str());
        return -1;
    }

    ++m_numContents;
    int count = 0;
    for (Contents::iterator i = m_contents.begin(); i != m_contents.end(); ++i, ++count)
    {
        if (!i->getNetworkId().isValid())
        {
            *i = id;
            return count;
        }
    }
    m_contents.push_back(id);
    return count;
}

int Container::find(const NetworkId &item, ContainerErrorCode &error) const
{
    error = CEC_Success;
    int count = 0;
    for (Contents::const_iterator i = m_contents.begin(); i != m_contents.end(); ++i, ++count)
        if (i->getNetworkId() == item)
            return count;
    error = CEC_NotFound;
    return -1;
}

void Container::addToWorld()
{
    for (Contents::const_iterator i = m_contents.begin(); i != m_contents.end(); ++i)
    {
        Object *const obj = i->getObject();
        if (obj && isContentItemExposedWith(*obj))
            obj->addToWorld();
    }
}

void Container::removeFromWorld()
{
    for (Contents::const_iterator i = m_contents.begin(); i != m_contents.end(); ++i)
    {
        Object *const obj = i->getObject();
        if (obj && isContentItemExposedWith(*obj))
            obj->removeFromWorld();
    }
}

bool Container::isContentItemObservedWith(const Object &) const { return false; }
bool Container::isContentItemExposedWith(const Object &) const { return false; }
bool Container::canContentsBeObservedWith() const { return false; }

// alter every content item that is initialised, not exposed with the container and not a child object; killed items leave the container and die
void Container::alter(float time)
{
    if (!Object::shouldObjectsAlterChildrenAndContents())
        Fatal("Container::alter called when containers should not be altering!");

    std::vector<Object *> objectsToDelete;
    for (Contents::const_iterator i = m_contents.begin(); i != m_contents.end(); ++i)
    {
        Object *const obj = i->getObject();
        if (obj && obj->isInitialized() && !isContentItemExposedWith(*obj) && !obj->isChildObject())
        {
            ObjectExternals::hooks().alterSchedulerSyncChild(obj);   // AlterScheduler::setMostRecentAlterTime
            if (obj->alter(time) == AlterResult::cms_kill)
                objectsToDelete.push_back(obj);
        }
    }
    for (size_t j = 0; j < objectsToDelete.size(); ++j)
    {
        Object *const objectToKill = objectsToDelete[j];
        ContainerErrorCode error = CEC_Success;
        (void)remove(*objectToKill, error);
        delete objectToKill;
    }
}

bool Container::isItemContained(const NetworkId &item, ContainerErrorCode &error) const { return find(item, error) != -1; }

bool Container::remove(Object &item, ContainerErrorCode &error)
{
    error = CEC_Unknown;
    bool retval = false;
    ContainedByProperty *const property = item.getContainedByProperty();
    if (!property)
    {
        WarningStrictFatal("Cannot remove an item that has no containedby property");
        return false;
    }
    if (property->getContainedBy() != &getOwner())
    {
        WarningStrictFatal("Cannot remove an item [%s] from container [%s] whose containedBy says it isn't in this container.",
                           item.getNetworkId().getValueString().c_str(), getOwner().getNetworkId().getValueString().c_str());
        error = CEC_NotFound;
        return false;
    }
    retval = internalRemoveItem(item);
    if (retval)
    {
        error = CEC_Success;
        property->setContainedBy(NetworkId(), true);
    }
    return retval;
}

const Container::ContainedItem &Container::getContents(int position) const { return m_contents[static_cast<size_t>(position)]; }

// the strings are the ones
void Container::debugPrint(std::string &buffer) const
{
    char tempBuffer[1024];
    buffer += "====[BEGIN: container]====\n";
    std::snprintf(tempBuffer, sizeof(tempBuffer), "container id [%s]: contains [%d] objects.\n", getOwner().getNetworkId().getValueString().c_str(),
                  static_cast<int>(m_contents.size()));
    buffer += tempBuffer;
    int index = 0;
    for (Contents::const_iterator it = m_contents.begin(); it != m_contents.end(); ++it, ++index)
    {
        Object const *const object = it->getObject();
        std::snprintf(tempBuffer, sizeof(tempBuffer), "\tindex [%d]: object id [%s], template [%s]\n", index, it->getNetworkId().getValueString().c_str(),
                      object ? object->getObjectTemplateName() : "<getObject() reported NULL object>");
        buffer += tempBuffer;
    }
    buffer += "====[END:   container]====\n";
}

// clears the slot of the item (the slot stays so positions of the other items do not move)
bool Container::internalRemoveItem(const Object &item)
{
    for (Contents::iterator i = m_contents.begin(); i != m_contents.end(); ++i)
    {
        if (i->getNetworkId() == item.getNetworkId())
        {
            *i = NetworkId();
            --m_numContents;
            return true;
        }
    }
    return false;
}

bool Container::remove(ContainerIterator &pos, ContainerErrorCode &error)
{
    error = CEC_Success;
    if (!pos.m_iterator->getNetworkId().isValid())
    {
        error = CEC_Unknown;
        return false;
    }
    Object *const obj = pos.m_iterator->getObject();
    ContainedByProperty *const property = obj ? obj->getContainedByProperty() : nullptr;
    if (property)
    {
        if (property->getContainedBy() != &getOwner())
        {
            WarningStrictFatal("Cannot remove an item [%s] from container [%s] whose containedBy says it isn't in this container.",
                               pos.m_iterator->getNetworkId().getValueString().c_str(), getOwner().getNetworkId().getValueString().c_str());
            error = CEC_NotFound;
            return false;
        }
        property->setContainedBy(NetworkId(), true);
    }
    else
        WarningStrictFatal("Cannot remove an item that has no containedby property");

    *pos.m_iterator = NetworkId();
    --m_numContents;
    return true;
}

bool Container::mayAdd(const Object &item, ContainerErrorCode &error) const
{
    error = CEC_Success;
    if (item.getNetworkId() == getOwner().getNetworkId())
    {
        error = CEC_AddSelf;
        return false;
    }

    if (ConfigSharedObject::getContainerLoopChecking())
    {
        if (item.getContainerProperty())
        {
            const ContainedByProperty *cbIter = getOwner().getContainedByProperty();
            if (cbIter)
            {
                NetworkId iterId = cbIter->getContainedByNetworkId();
                if (iterId.isValid())
                {
                    std::vector<NetworkId> checkVector;
                    checkVector.reserve(10);
                    checkVector.push_back(getOwner().getNetworkId());
                    for (int count = 0; iterId.isValid(); ++count)
                    {
                        if (count > ConfigSharedObject::getContainerMaxDepth())
                        {
                            Warning("Too deep a container heirarchy");
                            error = CEC_TooDeep;
                            return false;
                        }
                        checkVector.push_back(iterId);
                        const Object *const obj = cbIter->getContainedBy();
                        iterId = NetworkId();
                        if (obj)
                        {
                            cbIter = obj->getContainedByProperty();
                            if (cbIter)
                                iterId = cbIter->getContainedByNetworkId();
                        }
                    }
                    if (std::find(checkVector.begin(), checkVector.end(), item.getNetworkId()) != checkVector.end())
                    {
                        error = CEC_AlreadyIn;
                        return false;
                    }
                }
            }
        }
    }

    if (containerCheckDepth(*this) > ConfigSharedObject::getContainerMaxDepth())
    {
        error = CEC_TooDeep;
        return false;
    }

    if (item.getNetworkId() == getOwner().getNetworkId())
    {
        error = CEC_AddSelf;
        return false;
    }
    return true;
}

int Container::depersistContents(const Object &item)
{
    const CachedNetworkId id(item.getNetworkId());
    return insertNewItem(id);
}

bool Container::internalItemRemoved(const Object &item) { return internalRemoveItem(item); }
