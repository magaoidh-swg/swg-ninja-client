// CombatActionSupport.h -- small helpers shared by the combat playback actions: script variable reads with the defaults the original passes, and the
// Object -> AudioObject conversion of Audio::attachSound.
//
#ifndef SWG_CLIENT_GAME_COMBAT_COMBATACTIONSUPPORT_H
#define SWG_CLIENT_GAME_COMBAT_COMBATACTIONSUPPORT_H

#include "PlaybackScript.h"
#include "Tag.h"

#include <string>

class Object;
class SoundId;

namespace CombatActionSupport
{
    inline std::string getString(const PlaybackScript &script, Tag tag, const char *defaultValue = "")
    {
        std::string value(defaultValue);
        script.getStringVariable(tag, value);
        return value;
    }
    inline float getFloat(const PlaybackScript &script, Tag tag, float defaultValue)
    {
        float value = defaultValue;
        script.getFloatVariable(tag, value);
        return value;
    }
    inline int getInt(const PlaybackScript &script, Tag tag, int defaultValue)
    {
        int value = defaultValue;
        script.getIntVariable(tag, value);
        return value;
    }

    // Audio::attachSound(soundTemplateName, object, hardpointName) through the Object -> AudioObject adapter; the sound plays on `object` (null object: nothing)
    SoundId attachSound(const char *soundTemplateName, Object *object, const char *hardpointName);
    // Audio::stopSound(soundId, fadeOutTime)
    void stopSound(const SoundId &soundId, float fadeOutTime);
}

#endif
