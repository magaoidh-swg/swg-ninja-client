// ParticleExternals.h -- the seams between the clientParticle runtime and the subsystems that are NOT part of it.
//
#ifndef SWG_CLIENT_PARTICLE_RUNTIME_PARTICLEEXTERNALS_H
#define SWG_CLIENT_PARTICLE_RUNTIME_PARTICLEEXTERNALS_H

#include "AudioTypes.h"
#include "Vector.h"

#include "Colors.h"

class Camera;
class Object;

// ---------------------------------------------------------------------------------------------------------------------
// The slice of the world the particle code reads.  The default answers "no terrain" (the original skips every terrain query without a TerrainObject).
class ParticleWorld
{
public:
    virtual ~ParticleWorld() {}

    // TerrainObject::getInstance != null
    virtual bool hasTerrain() const { return false; }
    // TerrainObject::getHeight: true when the position is over the terrain; height_w and the surface normal are filled in
    virtual bool getTerrainHeight(const Vector &position_w, float &height_w, Vector &normal_w) const
    {
        (void)position_w;
        (void)height_w;
        (void)normal_w;
        return false;
    }
    // TerrainObject::getFogColor (the colour the time-of-day blend of the quad particles mixes in): false without a terrain
    virtual bool getFogColor(PackedRgb &fogColor) const
    {
        (void)fogColor;
        return false;
    }
    // TerrainObject::collide (start, end, CollisionInfo): true on a hit, point / normal of the hit
    virtual bool collideTerrain(const Vector &start_w, const Vector &end_w, Vector &point_w, Vector &normal_w) const
    {
        (void)start_w;
        (void)end_w;
        (void)point_w;
        (void)normal_w;
        return false;
    }
};

namespace ParticleExternals
{
    // the world ParticleEmitter::updateSingleParticle talks to (not owned); nullptr restores the "no terrain" default
    void setWorld(const ParticleWorld *world);
    const ParticleWorld &world();

    struct AudioHooks
    {
        // Audio::attachSound(path, object): the sound follows the particle emitter's object
        SoundId (*attachSound)(const char *path, Object *object);
        // Audio::stopSound(soundId, fadeOutTime)
        void (*stopSound)(const SoundId &soundId, float fadeOutTime);
        // Audio::isSoundValid
        bool (*isSoundValid)(const SoundId &soundId);
    };
    AudioHooks &audio();
    void resetAudioHooks();

    // RenderWorld::addObjectNotifications for the objects the runtime creates (emitter objects, attachments, mesh particles)
    void addRenderNotifications(Object &object);

    // log "UNIMPLEMENTED: <what>" once per distinct text (never silently succeeds)
    void unimplemented(const char *what);
}

#endif
