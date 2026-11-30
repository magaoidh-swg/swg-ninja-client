// AudioBindings.h -- binds the audio seams of the reconstructed game libraries to clientAudio through the Object -> AudioObject adapter.
//
#ifndef SWG_CLIENT_GAME_AUDIO_AUDIOBINDINGS_H
#define SWG_CLIENT_GAME_AUDIO_AUDIOBINDINGS_H

#include "AudioTypes.h"

namespace AudioBindings
{
    void install();

    // the quest timer alarm of (also callable directly): stops a still playing alarm, then plays the alarm loop and keeps its SoundId
    void startQuestAlarm();
    void stopQuestAlarm();
    // the alarm's SoundId
    const SoundId &getQuestAlarmSound();
}

#endif
