// AudioBindings.cpp -- see AudioBindings.h.
#include "AudioBindings.h"

#include "Audio.h"
#include "ClientDataFileExternals.h"
#include "DatapadExternals.h"
#include "ObjectAudioAdapter.h"
#include "Object.h"
#include "ParticleExternals.h"
#include "ShipObjectExternals.h"
#include "SoundTemplate.h"
#include "WingDynamics.h"

namespace
{
    SoundId s_questAlarmSound;

    SoundId particleAttachSound(const char *path, Object *object)
    {
        return Audio::attachSound(path, ObjectAudio::adapterFor(object));
    }

    SoundId clientDataFileAttachSound(const char *soundTemplateName, Object &object)
    {
        return Audio::attachSound(soundTemplateName, ObjectAudio::adapterFor(&object), nullptr);
    }

    void clientDataFileStopSound(const SoundId &soundId, float fadeOutTime)
    {
        Audio::stopSound(soundId, fadeOutTime);
    }

    void wingPlaySound(const SoundTemplate *soundTemplate, const Vector &position_w, Object *owner)
    {
        // name, owner->getPosition_w, owner->getParentCell
        Audio::playSound(soundTemplate->getName(), position_w, ObjectAudio::cellFor(owner ? owner->getParentCell() : nullptr));
    }

    void shipPlaySound(const char *soundPath)
    {
        (void)Audio::playSound(soundPath);                                                         // parent cell NULL
    }
}

void AudioBindings::startQuestAlarm()
{
    if (s_questAlarmSound.isValid())
        Audio::stopSound(s_questAlarmSound, 0.0f);
    s_questAlarmSound = Audio::playSound("sound/amb_alarm_air_raid_lp.snd");
}

void AudioBindings::stopQuestAlarm()
{
    if (s_questAlarmSound.isValid())
    {
        Audio::stopSound(s_questAlarmSound, 0.0f);
        s_questAlarmSound.invalidate();
    }
}

const SoundId &AudioBindings::getQuestAlarmSound() { return s_questAlarmSound; }

void AudioBindings::install()
{
    ParticleExternals::audio().attachSound = &particleAttachSound;

    ClientDataFileExternals::Hooks &cdf = ClientDataFileExternals::hooks();
    cdf.attachSound = &clientDataFileAttachSound;
    cdf.stopSound = &clientDataFileStopSound;

    WingDynamics::externals().playSound = &wingPlaySound;

    DatapadExternals::Hooks &datapad = DatapadExternals::hooks();
    datapad.startQuestAlarmSound = &AudioBindings::startQuestAlarm;
    datapad.stopQuestAlarmSound = &AudioBindings::stopQuestAlarm;

    ShipObjectExternals::hooks().playSound = &shipPlaySound;
}
