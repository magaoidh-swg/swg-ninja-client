// SwgCuiContainerProviderDraft.cpp -- see SwgCuiContainerProviderDraft.h.
#include "SwgCuiContainerProviderDraft.h"

#include "Callback.h"
#include "ClientObject.h"
#include "CraftMessages.h"
#include "CreatureObject.h"
#include "DraftSchematicInfo.h"
#include "DraftSchematicManager.h"
#include "SwgCuiContainerProviderFilter.h"
#include "SwgCuiProviderHost.h"
#include "Transceiver.h"

#include <algorithm>

// the base constructor, the object vector, the callback and the receiver of DraftSchematicManager::Messages::Changed
SwgCuiContainerProviderDraft::SwgCuiContainerProviderDraft()
: SwgCuiContainerProvider(), m_objects(new ObjectWatcherVector), m_callback(new MessageDispatch::Callback)
{
    m_callback->connect(*this, &SwgCuiContainerProviderDraft::onDraftSchematicsChanged, static_cast<CraftMessages::DraftSchematicsChanged *>(nullptr));
}

SwgCuiContainerProviderDraft::~SwgCuiContainerProviderDraft()
{
    delete m_callback;
    m_callback = nullptr;
    delete m_objects;
    m_objects = nullptr;
}

// Game::getPlayer == the changed creature
void SwgCuiContainerProviderDraft::onDraftSchematicsChanged(const CreatureObject &creature)
{
    const ClientObject *const player = SwgCuiProviderHost::get().getClientPlayer();
    if (static_cast<const Object *>(player) == static_cast<const Object *>(&creature))
        setContentDirty(true);
}

// refresh when dirty, then copy the list (the vector assignment of the original keeps the watcher copies)
void SwgCuiContainerProviderDraft::getObjectVector(ObjectWatcherVector &owv)
{
    if (isContentDirty())
        updateObjectVector();

    if (m_objects != &owv)
        owv = *m_objects;
}

// every draft schematic of the player with a client object that passes the filter and has an appearance is put in `allSet`; the ones that are not in
// `currentSet` yet are appended to the object list.  Returns whether something was appended.
bool SwgCuiContainerProviderDraft::appendNewObjects(const ObjectSet &currentSet, ObjectSet &allSet)
{
    const Filter *const filter = getFilter();
    bool appended = false;

    DraftSchematicManager::InfoVector infos;
    DraftSchematicManager::getPlayerDraftSchematics(infos);

    for (DraftSchematicManager::InfoVector::const_iterator it = infos.begin(); it != infos.end(); ++it)
    {
        const DraftSchematicInfo *const info = *it;
        ClientObject *const obj = info->getClientObject();   // when not created yet
        if (obj && (!filter || filter->showObject(*obj)) && obj->getAppearance() != nullptr)
        {
            allSet.insert(obj);
            if (currentSet.find(obj) == currentSet.end())
            {
                m_objects->push_back(ObjectWatcher(obj));
                appended = true;
            }
        }
    }
    return appended;
}

void SwgCuiContainerProviderDraft::updateObjectVector()
{
    const Filter *const filter = getFilter();
    ObjectSet currentSet;

    // drop the objects that are gone or that the filter does not show; the rest is the current set
    for (ObjectWatcherVector::iterator it = m_objects->begin(); it != m_objects->end();)
    {
        const ClientObject *const obj = it->getPointer();
        if (!obj || (filter && !filter->showObject(*obj)))
            it = m_objects->erase(it);
        else
        {
            currentSet.insert(obj);
            ++it;
        }
    }

    ObjectSet allSet;
    appendNewObjects(currentSet, allSet);

    // an object of the current set the schematics do not list any more leaves the list (the matching ones are only consumed from the all set in the original)
    for (ObjectSet::const_iterator it = currentSet.begin(); it != currentSet.end(); ++it)
    {
        const ClientObject *const obj = *it;
        if (allSet.find(obj) == allSet.end())
        {
            m_objects->erase(std::remove_if(m_objects->begin(), m_objects->end(), [obj](const ObjectWatcher &w) { return w.getPointer() == obj; }), m_objects->end());
        }
        else
            allSet.erase(obj);
    }

    setContentDirty(false);
}
