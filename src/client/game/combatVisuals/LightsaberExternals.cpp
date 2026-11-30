// LightsaberExternals.cpp -- see LightsaberExternals.h.
#include "LightsaberExternals.h"

#include "Appearance.h"
#include "Audio.h"
#include "ClientEventManager.h"
#include "CrcStrings.h"
#include "Fatal.h"
#include "Shader.h"

#include <set>
#include <string>

namespace
{
    std::set<std::string> s_reported;
    int s_unimplementedCount = 0;

    Appearance *defaultCreateBladeAppearance(float, Shader *shader)
    {
        LightsaberExternals::unimplemented("BladeTemplate::createAppearance: BeamAppearance is not reconstructed; the lightsaber has no blade appearance");
        if (shader)
            shader->release();
        return nullptr;
    }

    void defaultSetBladeLength(Appearance &, float)
    {
        LightsaberExternals::unimplemented("BeamAppearance::setLength: BeamAppearance is not reconstructed; the blade length is not applied");
    }

    SoundId defaultAttachSound(const char *, Object &, const char *)
    {
        LightsaberExternals::unimplemented("Audio::attachSound(name, object, hardpoint) for the lightsaber hum: no Object -> AudioObject adapter installed; the sound is not attached");
        return SoundId();
    }

    void defaultStopSound(const SoundId &soundId, float fadeOutTime)
    {
        Audio::stopSound(soundId, fadeOutTime);   // clientAudio; it only needs the SoundId, no Object -> AudioObject adapter
    }

    bool defaultPlayEvent(const CrcLowerString &eventType, Object *target, const Object *binding, const CrcLowerString &hardpoint)
    {
        return ClientEventManager::playEvent(eventType, target, binding, hardpoint);
    }

    bool defaultPlayEventOnObject(const CrcLowerString &eventType, Object *object, const CrcLowerString &hardpoint)
    {
        return ClientEventManager::playEvent(eventType, object, hardpoint);
    }

    LightsaberExternals::Hooks makeDefaultHooks()
    {
        LightsaberExternals::Hooks h = {};
        h.createBladeAppearance = &defaultCreateBladeAppearance;
        h.setBladeLength = &defaultSetBladeLength;
        h.attachSound = &defaultAttachSound;
        h.stopSound = &defaultStopSound;
        h.playEvent = &defaultPlayEvent;
        h.playEventOnObject = &defaultPlayEventOnObject;
        return h;
    }

    LightsaberExternals::Hooks s_hooks = makeDefaultHooks();
}

LightsaberExternals::Hooks &LightsaberExternals::hooks() { return s_hooks; }
void LightsaberExternals::resetHooks() { s_hooks = makeDefaultHooks(); }

void LightsaberExternals::unimplemented(const char *what)
{
    ++s_unimplementedCount;
    if (s_reported.insert(what).second)
        FoundationDebug::reportf(FoundationDebug::RF_log, "UNIMPLEMENTED: %s\n", what);
}

int LightsaberExternals::getUnimplementedCount() { return s_unimplementedCount; }
