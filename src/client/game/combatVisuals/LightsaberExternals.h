// LightsaberExternals.h -- the seams of the lightsaber classes to classes that live in other libraries.
//
// The blade of a lightsaber is a BeamAppearance (RTTI "BeamAppearance", vtable, constructor, setLength
// src/client/objectSpecial).  It is not part of this library: CombatVisualsInstall binds the blade hooks to it; the default hooks log "UNIMPLEMENTED"
// once and the lightsaber has no visible blade (the hilt, the blade state machine, the glow light, the clash events and the extent are complete).
#ifndef SWG_CLIENT_GAME_COMBATVISUALS_LIGHTSABEREXTERNALS_H
#define SWG_CLIENT_GAME_COMBATVISUALS_LIGHTSABEREXTERNALS_H

#include "AudioTypes.h"

class Appearance;
class CrcLowerString;
class Object;
class Shader;

namespace LightsaberExternals
{
    struct Hooks
    {
        // BladeTemplate::createAppearance -> new BeamAppearance(0, width, shader); the shader is the modifiable shader
        // fetched from the blade shader template; the beam keeps it.  Default: UNIMPLEMENTED, releases the shader and returns NULL.
        Appearance *(*createBladeAppearance)(float width, Shader *shader);
        // BeamAppearance::setLength.  Default: UNIMPLEMENTED, nothing.
        void (*setBladeLength)(Appearance &blade, float length);
        // Audio::attachSound(soundTemplateName, object, hardpointName) (it needs the Object -> AudioObject adapter, ObjectAudioAdapter in game/audio, which
        // CombatVisualsInstall binds).  Default: UNIMPLEMENTED, returns the invalid SoundId.
        SoundId (*attachSound)(const char *soundTemplateName, Object &object, const char *hardpointName);
        // Audio::stopSound(soundId, fadeOutTime).  Default: Audio::stopSound of clientAudio.
        void (*stopSound)(const SoundId &soundId, float fadeOutTime);
        // ClientEventManager::playEvent(eventType, objectToPlayEffectOn, objectWithEventBinding, hardpoint) (the clash events).  Default: ClientEventManager.
        bool (*playEvent)(const CrcLowerString &eventType, Object *objectToPlayEffectOn, const Object *objectWithEventBinding, const CrcLowerString &hardpoint);
        // ClientEventManager::playEvent(eventType, object, hardpoint) (blade on / blade off).  Default: ClientEventManager.
        bool (*playEventOnObject)(const CrcLowerString &eventType, Object *object, const CrcLowerString &hardpoint);
    };

    Hooks &hooks();
    void resetHooks();
    void unimplemented(const char *what);        // logs "UNIMPLEMENTED: <what>" once per distinct text
    int  getUnimplementedCount();
}

#endif
