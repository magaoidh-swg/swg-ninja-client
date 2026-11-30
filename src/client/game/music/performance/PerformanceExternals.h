// PerformanceExternals.h -- the seams of the player performance classes (PlayerMusicManager::Musician, PlayerMusicManager::ParticleSystem and the performance part
// of PlayerMusicManager) to the neighbouring libraries: clientAudio, the particle runtime, the object appearance list, the render world, the skeletal animation
// resolver and Game.
//
#ifndef SWG_CLIENT_GAME_MUSIC_PERFORMANCE_PERFORMANCEEXTERNALS_H
#define SWG_CLIENT_GAME_MUSIC_PERFORMANCE_PERFORMANCEEXTERNALS_H

#include "AudioTypes.h"

class Appearance;
class CreatureObject;
class Object;

namespace PerformanceExternals
{
    // the clientAudio calls of the Musician and of the band logic of PlayerMusicManager
    struct AudioHooks
    {
        // Audio::attachSound(path, object) (the object reaches clientAudio as its ObjectAudioAdapter)
        SoundId (*attachSound)(const char *path, Object *object);
        // Audio::stopSound(soundId, fadeOutTime)
        void (*stopSound)(const SoundId &soundId, float fadeOutTime);
        // Audio::isSoundValid
        bool (*isSoundValid)(const SoundId &soundId);
        // Audio::setAutoDelete
        void (*setAutoDelete)(const SoundId &soundId, bool autoDelete);
        // Audio::setSoundVolume
        void (*setSoundVolume)(const SoundId &soundId, float volume);
        // Audio::setCurrentSoundTime
        void (*setCurrentSoundTime)(const SoundId &soundId, int milliSecond);
        // Audio::getCurrentSoundTime
        bool (*getCurrentSoundTime)(const SoundId &soundId, int &milliSecond);
        // Audio::setEndOfSampleCallBack
        void (*setEndOfSampleCallBack)(const SoundId &soundId, void (*callBack)());
        // Audio::isEnabled
        bool (*isEnabled)();
        // Audio::alter(0.0f, listener), the listener being the current camera of the GroundScene (dynamic_cast) or NULL without a
        // GroundScene.  The default is the NULL listener.
        void (*alterListener)();
    };
    AudioHooks &audio();
    void resetAudioHooks();

    struct Hooks
    {
        // Game::getPlayerCreature.  Default: the creature of ClientObjectExternals' getPlayer (Game::getPlayer), NULL without one.
        CreatureObject *(*getPlayerCreature)();
        // AppearanceTemplateList::createAppearance (NULL when the template does not exist)
        Appearance *(*createParticleAppearance)(const char *path);
        // RenderWorld::addObjectNotifications (the object of a particle system)
        void (*addObjectNotifications)(Object &object);
        // dynamic_cast<SkeletalAppearance2 *>(creature->getAppearance) then TransformAnimationResolver::playAction(CrcLowerString(actionName)
        // &animationId, &animationIsAdd, NULL).  Nothing happens for a creature without a skeletal appearance.
        void (*playSkillAction)(CreatureObject &creature, const char *actionName);
    };
    Hooks &hooks();
    void resetHooks();
}

#endif
