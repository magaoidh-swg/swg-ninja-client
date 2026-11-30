// PerformanceExternals.cpp -- the default (real) implementations of the performance seams; see PerformanceExternals.h.
#include "PerformanceExternals.h"

#include "Appearance.h"
#include "AppearanceTemplateList.h"
#include "Audio.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "CrcStrings.h"
#include "CreatureObject.h"
#include "ObjectAudioAdapter.h"
#include "RenderWorld.h"
#include "SkeletalAppearance2.h"
#include "TransformAnimationResolver.h"

namespace
{
    SoundId defaultAttachSound(const char *path, Object *object) { return Audio::attachSound(path, ObjectAudio::adapterFor(object)); }
    void defaultStopSound(const SoundId &soundId, float fadeOutTime) { Audio::stopSound(soundId, fadeOutTime); }
    bool defaultIsSoundValid(const SoundId &soundId) { return Audio::isSoundValid(soundId); }
    void defaultSetAutoDelete(const SoundId &soundId, bool autoDelete) { Audio::setAutoDelete(soundId, autoDelete); }
    void defaultSetSoundVolume(const SoundId &soundId, float volume) { Audio::setSoundVolume(soundId, volume); }
    void defaultSetCurrentSoundTime(const SoundId &soundId, int milliSecond) { Audio::setCurrentSoundTime(soundId, milliSecond); }
    bool defaultGetCurrentSoundTime(const SoundId &soundId, int &milliSecond) { return Audio::getCurrentSoundTime(soundId, milliSecond); }
    void defaultSetEndOfSampleCallBack(const SoundId &soundId, void (*callBack)()) { Audio::setEndOfSampleCallBack(soundId, callBack); }
    bool defaultIsEnabled() { return Audio::isEnabled(); }
    void defaultAlterListener() { Audio::alter(0.0f, nullptr); }

    PerformanceExternals::AudioHooks makeAudioDefaults()
    {
        PerformanceExternals::AudioHooks h;
        h.attachSound = &defaultAttachSound;
        h.stopSound = &defaultStopSound;
        h.isSoundValid = &defaultIsSoundValid;
        h.setAutoDelete = &defaultSetAutoDelete;
        h.setSoundVolume = &defaultSetSoundVolume;
        h.setCurrentSoundTime = &defaultSetCurrentSoundTime;
        h.getCurrentSoundTime = &defaultGetCurrentSoundTime;
        h.setEndOfSampleCallBack = &defaultSetEndOfSampleCallBack;
        h.isEnabled = &defaultIsEnabled;
        h.alterListener = &defaultAlterListener;
        return h;
    }

    CreatureObject *defaultGetPlayerCreature()
    {
        Object *const player = ClientObjectExternals::hooks().getPlayer();
        ClientObject *const clientObject = player ? player->asClientObject() : nullptr;
        return clientObject ? clientObject->asCreatureObject() : nullptr;
    }
    Appearance *defaultCreateParticleAppearance(const char *path) { return AppearanceTemplateList::createAppearance(path); }
    void defaultAddObjectNotifications(Object &object) { RenderWorld::addObjectNotifications(object); }
    void defaultPlaySkillAction(CreatureObject &creature, const char *actionName)
    {
        SkeletalAppearance2 *const appearance = dynamic_cast<SkeletalAppearance2 *>(creature.getAppearance());                                         // on +0x28
        if (appearance)
        {
            int animationId = 0;
            bool animationIsAdd = false;
            appearance->getAnimationResolver().playAction(CrcLowerString(actionName), animationId, animationIsAdd, nullptr);
        }
    }

    PerformanceExternals::Hooks makeDefaults()
    {
        PerformanceExternals::Hooks h;
        h.getPlayerCreature = &defaultGetPlayerCreature;
        h.createParticleAppearance = &defaultCreateParticleAppearance;
        h.addObjectNotifications = &defaultAddObjectNotifications;
        h.playSkillAction = &defaultPlaySkillAction;
        return h;
    }

    PerformanceExternals::AudioHooks s_audio = makeAudioDefaults();
    PerformanceExternals::Hooks s_hooks = makeDefaults();
}

PerformanceExternals::AudioHooks &PerformanceExternals::audio() { return s_audio; }
void PerformanceExternals::resetAudioHooks() { s_audio = makeAudioDefaults(); }
PerformanceExternals::Hooks &PerformanceExternals::hooks() { return s_hooks; }
void PerformanceExternals::resetHooks() { s_hooks = makeDefaults(); }
