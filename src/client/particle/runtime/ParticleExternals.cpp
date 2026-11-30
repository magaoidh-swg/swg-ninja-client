// ParticleExternals.cpp -- the default world, the default audio hooks and the UNIMPLEMENTED log of the particle runtime.
#include "ParticleExternals.h"

#include "Audio.h"
#include "ClientObjectServices.h"
#include "Object.h"
#include "UtilityDiag.h"

#include <set>
#include <string>

namespace
{
    const ParticleWorld *s_world = nullptr;

    // the world used when none is installed: no terrain object (the original skips every terrain query then)
    const ParticleWorld &defaultWorld()
    {
        static const ParticleWorld noWorld;
        return noWorld;
    }

    SoundId defaultAttachSound(const char *, Object *)
    {
        ParticleExternals::unimplemented("Audio::attachSound for a particle emitter: the audio library attaches sounds to AudioObject, which the sharedObject Object is not");
        return SoundId();
    }
    void defaultStopSound(const SoundId &soundId, float fadeOutTime)
    {
        if (Audio::isInstalled())
            Audio::stopSound(soundId, fadeOutTime);
    }
    bool defaultIsSoundValid(const SoundId &soundId) { return Audio::isSoundValid(soundId); }   // false without an installed audio system

    ParticleExternals::AudioHooks makeAudioDefaults()
    {
        ParticleExternals::AudioHooks hooks;
        hooks.attachSound = &defaultAttachSound;
        hooks.stopSound = &defaultStopSound;
        hooks.isSoundValid = &defaultIsSoundValid;
        return hooks;
    }

    ParticleExternals::AudioHooks &audioHooks()
    {
        static ParticleExternals::AudioHooks hooks = makeAudioDefaults();
        return hooks;
    }

    std::set<std::string> &loggedMessages()
    {
        static std::set<std::string> logged;
        return logged;
    }
}

void ParticleExternals::setWorld(const ParticleWorld *world) { s_world = world; }
const ParticleWorld &ParticleExternals::world() { return s_world ? *s_world : defaultWorld(); }

ParticleExternals::AudioHooks &ParticleExternals::audio() { return audioHooks(); }
void ParticleExternals::resetAudioHooks() { audioHooks() = makeAudioDefaults(); }

// RenderWorld::addObjectNotifications (bound by the client; the default does nothing, like ClientObjectHost)
void ParticleExternals::addRenderNotifications(Object &object)
{
    const ClientObjectHost &host = ClientObjectHost::get();
    if (host.renderWorldAddObjectNotification)
        host.renderWorldAddObjectNotification(&object);
}

void ParticleExternals::unimplemented(const char *what)
{
    if (loggedMessages().insert(what).second)
        UtilityDiag::unimplemented(what);
}
