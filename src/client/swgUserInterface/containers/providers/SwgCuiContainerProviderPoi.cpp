// SwgCuiContainerProviderPoi.cpp -- see SwgCuiContainerProviderPoi.h.
#include "SwgCuiContainerProviderPoi.h"

#include "ClientWaypointObject.h"
#include "Fatal.h"
#include "SwgCuiContainerProviderFilter.h"
#include "SwgCuiProviderHost.h"

SwgCuiContainerProviderPoi::SwgCuiContainerProviderPoi() : SwgCuiContainerProvider(), m_objects(new ObjectWatcherVector), m_sceneId() {}

SwgCuiContainerProviderPoi::~SwgCuiContainerProviderPoi()
{
    delete m_objects;
    m_objects = nullptr;
}

void SwgCuiContainerProviderPoi::getObjectVector(ObjectWatcherVector &objects)
{
    if (m_sceneId != SwgCuiProviderHost::get().getSceneId())
        setContentDirty(true);

    if (isContentDirty())
        updateObjectVector();

    objects = *m_objects;
}

bool SwgCuiContainerProviderPoi::populateFromData()
{
    bool changed = false;
    const std::vector<ClientWaypointObject *> &pois = SwgCuiProviderHost::get().getPoiData();   // CuiPoiManager::getData

    m_objects->clear();

    const Filter *const filter = getFilter();
    for (std::vector<ClientWaypointObject *>::const_iterator it = pois.begin(); it != pois.end(); ++it)
    {
        ClientWaypointObject *const wp = *it;
        if (wp && (!filter || filter->showObject(*wp)))
        {
            m_objects->push_back(ObjectWatcher(wp));
            changed = true;
        }
    }
    return changed;
}

void SwgCuiContainerProviderPoi::updateObjectVector()
{
    populateFromData();
    m_sceneId = SwgCuiProviderHost::get().getSceneId();
    setContentDirty(false);
}

void SwgCuiContainerProviderPoi::setObjectSorting(const IntVector &sortedIndices)
{
    if (sortedIndices.size() != m_objects->size())
    {
        Warning("bad vector sizes");
        return;
    }

    ObjectWatcherVector newObjects;
    const int size = static_cast<int>(m_objects->size());
    newObjects.reserve(static_cast<size_t>(size));

    for (IntVector::const_iterator it = sortedIndices.begin(); it != sortedIndices.end(); ++it)
    {
        const int index = *it;
        if (index < 0 || index >= size)
            return;   // the original stops without changing the list
        newObjects.push_back(ObjectWatcher((*m_objects)[static_cast<size_t>(index)].getPointer()));
    }

    *m_objects = newObjects;
    setContentDirty(true);
}
