// CombatActionSupport.cpp -- see CombatActionSupport.h.
#include "CombatActionSupport.h"

#include "Audio.h"
#include "AudioTypes.h"
#include "Object.h"
#include "ObjectAudioAdapter.h"

SoundId CombatActionSupport::attachSound(const char *soundTemplateName, Object *object, const char *hardpointName)
{
    if (!object)
        return SoundId();
    return Audio::attachSound(soundTemplateName, ObjectAudio::adapterFor(object), hardpointName);
}

void CombatActionSupport::stopSound(const SoundId &soundId, float fadeOutTime)
{
    Audio::stopSound(soundId, fadeOutTime);
}
