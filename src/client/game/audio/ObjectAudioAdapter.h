// ObjectAudioAdapter.h -- the Object -> AudioObject adapter of clientAudio and the listener update.
//
#ifndef SWG_CLIENT_GAME_AUDIO_OBJECTAUDIOADAPTER_H
#define SWG_CLIENT_GAME_AUDIO_OBJECTAUDIOADAPTER_H

#include "AudioObject.h"
#include "Watcher.h"

#include <cstddef>

class Object;
class CellProperty;

class ObjectAudioAdapter : public AudioObject
{
public:
    explicit ObjectAudioAdapter(Object &object);
    virtual ~ObjectAudioAdapter();

    virtual const Transform &getTransform_o2w() const;
    virtual const AudioCell *getParentCell() const;
    virtual bool hasHardpoints() const;                                                             // appearance->vtable[1] (isLoaded)
    virtual bool getHardpointTransform(const CrcString &hardpointName, Transform &out) const;       // appearance->vtable[0x38] (findHardpoint)

    Object *getObject() const { return m_object.getPointer(); }

private:
    ObjectAudioAdapter(const ObjectAudioAdapter &);
    ObjectAudioAdapter &operator=(const ObjectAudioAdapter &);

    Watcher<Object> m_object;
};

namespace ObjectAudio
{
    // the AudioCell of a CellProperty: the world cell for NULL / the world cell property, else one record per cell.  Its address is stable, so the pointer
    // comparisons of Sound2::isObstructed / isOccluded see the same cell for the same CellProperty
    const AudioCell *cellFor(const CellProperty *cell);
    // the adapter of the Object (created on first use; NULL for a NULL object)
    AudioObject *adapterFor(Object *object);
    const AudioObject *adapterFor(const Object *object);
    // the adapter the Object already has, or NULL (never creates one): for the lookups that only scan, like Audio::detachSound
    const AudioObject *findAdapter(const Object *object);
    // deletes the adapters whose Object is gone (their sounds lose the object first)
    void garbageCollect();
    std::size_t adapterCount();
    // drops every adapter (shutdown)
    void removeAll();

    // Audio::alter with the listener given as an Object (the camera of the scene): Audio::alter(deltaTime, adapterFor(listener)); a NULL listener passes NULL
    void alter(float deltaTime, const Object *listener);
}

#endif
