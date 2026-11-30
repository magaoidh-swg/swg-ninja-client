// SwgCuiContainerProviderDraft.h -- the container provider that lists the client objects of the draft schematics the player knows (the object the schematic would make), for the
// container views of the crafting pages.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CRAFTING_SWGCUICONTAINERPROVIDERDRAFT_H
#define SWG_CLIENT_SWGUSERINTERFACE_CRAFTING_SWGCUICONTAINERPROVIDERDRAFT_H

#include "SwgCuiContainerProvider.h"

#include <set>

class CreatureObject;
namespace MessageDispatch { class Callback; }

class SwgCuiContainerProviderDraft : public SwgCuiContainerProvider
{
public:
    SwgCuiContainerProviderDraft();
    virtual ~SwgCuiContainerProviderDraft();

    virtual void getObjectVector(ObjectWatcherVector &owv);

    // DraftSchematicManager::Messages::Changed: the content is dirty when the changed creature is the player
    void onDraftSchematicsChanged(const CreatureObject &creature);

    const ObjectWatcherVector &getObjects() const { return *m_objects; }

private:
    void updateObjectVector();
    typedef std::set<const ClientObject *> ObjectSet;
    bool appendNewObjects(const ObjectSet &currentSet, ObjectSet &allSet);

    ObjectWatcherVector *m_objects;                 // +0xC
    MessageDispatch::Callback *m_callback;          // +0x10
};

#endif
