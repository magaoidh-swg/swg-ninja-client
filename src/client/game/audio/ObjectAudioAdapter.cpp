// ObjectAudioAdapter.cpp -- see ObjectAudioAdapter.h.
#include "ObjectAudioAdapter.h"

#include "Appearance.h"
#include "Audio.h"
#include "CellProperty.h"
#include "Object.h"

#include <map>

namespace
{
    typedef std::map<const Object *, ObjectAudioAdapter *> AdapterMap;
    AdapterMap &adapters()
    {
        static AdapterMap s_adapters;
        return s_adapters;
    }

    // Sound2::isObstructed / isOccluded compare the CellProperty POINTERS of the sound and of the listener before they compare the owners
    // (+0x20): two objects in the same cell must yield the same AudioCell.  One AudioCell per CellProperty (never erased: the address stays valid for the sounds
    // that compare it; the owner is refreshed on every lookup in case a cell address is reused).
    typedef std::map<const CellProperty *, AudioCell> CellMap;
    CellMap &cells()
    {
        static CellMap s_cells;
        return s_cells;
    }
}

ObjectAudioAdapter::ObjectAudioAdapter(Object &object) : m_object(&object) {}

ObjectAudioAdapter::~ObjectAudioAdapter() {}

const Transform &ObjectAudioAdapter::getTransform_o2w() const
{
    if (const Object *const object = m_object.getPointer())
        return object->getTransform_o2w();
    return Transform::identity;   // the Object is gone
}

const AudioCell *ObjectAudioAdapter::getParentCell() const
{
    const Object *const object = m_object.getPointer();
    if (!object)
        return &AudioCell::world();
    return ObjectAudio::cellFor(object->getParentCell());   // never returns NULL for an object in the world
}

bool ObjectAudioAdapter::hasHardpoints() const
{
    const Object *const object = m_object.getPointer();
    const Appearance *const appearance = object ? object->getAppearance() : 0;
    return appearance && appearance->isLoaded();   // vtable slot 1
}

bool ObjectAudioAdapter::getHardpointTransform(const CrcString &hardpointName, Transform &out) const
{
    const Object *const object = m_object.getPointer();
    const Appearance *const appearance = object ? object->getAppearance() : 0;
    return appearance && appearance->findHardpoint(hardpointName, out);   // vtable slot 14
}

namespace ObjectAudio
{
    const AudioCell *cellFor(const CellProperty *cell)
    {
        if (!cell || cell == CellProperty::getWorldCellProperty())
            return &AudioCell::world();
        AudioCell &audioCell = cells()[cell];
        audioCell.ownerBuilding = cell->getPortalProperty();   // CellProperty + 0x20
        return &audioCell;
    }

    AudioObject *adapterFor(Object *object)
    {
        if (!object)
            return 0;
        AdapterMap &map = adapters();
        AdapterMap::iterator it = map.find(object);
        if (it != map.end())
        {
            if (it->second->getObject() == object)
                return it->second;
            // the address was reused by another Object after the old one died: retire the stale adapter
            it->second->getWatchedByList().clear();
            delete it->second;
            map.erase(it);
        }
        ObjectAudioAdapter *const adapter = new ObjectAudioAdapter(*object);
        map[object] = adapter;
        return adapter;
    }

    const AudioObject *adapterFor(const Object *object) { return adapterFor(const_cast<Object *>(object)); }

    const AudioObject *findAdapter(const Object *object)
    {
        if (!object)
            return 0;
        const AdapterMap &map = adapters();
        const AdapterMap::const_iterator it = map.find(object);
        // a stale adapter (the address was reused by another Object) is not this object's: it has no sound of this object
        return (it != map.end() && it->second->getObject() == object) ? it->second : 0;
    }

    void garbageCollect()
    {
        AdapterMap &map = adapters();
        for (AdapterMap::iterator it = map.begin(); it != map.end();)
        {
            if (it->second->getObject() == 0)
            {
                it->second->getWatchedByList().clear();   // the sounds that watched the adapter lose it
                delete it->second;
                it = map.erase(it);
            }
            else
                ++it;
        }
    }

    std::size_t adapterCount() { return adapters().size(); }

    void removeAll()
    {
        AdapterMap &map = adapters();
        for (AdapterMap::iterator it = map.begin(); it != map.end(); ++it)
        {
            it->second->getWatchedByList().clear();
            delete it->second;
        }
        map.clear();
    }

    void alter(float deltaTime, const Object *listener)
    {
        garbageCollect();
        Audio::alter(deltaTime, listener ? adapterFor(listener) : 0);
    }
}
