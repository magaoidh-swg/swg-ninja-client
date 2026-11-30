// TemporaryAttachedObjectAction.h -- the runtime action of the "TAOA" playback action template: attaches an object created from an object template to a hardpoint
// of a script actor's skeletal appearance (a weapon the attack needs), and a later action of the same script removes it again.
//
#ifndef SWG_CLIENT_GAME_COMBAT_TEMPORARYATTACHEDOBJECTACTION_H
#define SWG_CLIENT_GAME_COMBAT_TEMPORARYATTACHEDOBJECTACTION_H

#include "PlaybackAction.h"
#include "Watcher.h"

class Object;
class TemporaryAttachedObjectActionTemplate;

class TemporaryAttachedObjectAction : public PlaybackAction
{
public:
    explicit TemporaryAttachedObjectAction(const TemporaryAttachedObjectActionTemplate &actionTemplate);
    virtual ~TemporaryAttachedObjectAction();

    virtual void cleanup(PlaybackScript &script);
    virtual bool update(float deltaTime, PlaybackScript &script);

    Object *getTemporaryObject() const { return m_temporaryObject.getPointer(); }    // test support

    void destroyObject(PlaybackScript &script);

private:
    TemporaryAttachedObjectAction(const TemporaryAttachedObjectAction &);
    TemporaryAttachedObjectAction &operator=(const TemporaryAttachedObjectAction &);

    const TemporaryAttachedObjectActionTemplate &getOurTemplate() const;

    Watcher<Object> m_temporaryObject;      // +8
};

#endif
