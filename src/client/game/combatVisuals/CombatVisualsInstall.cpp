// CombatVisualsInstall.cpp -- see CombatVisualsInstall.h.
#include "CombatVisualsInstall.h"

#include "Appearance.h"
#include "AppearanceTemplateList.h"
#include "Audio.h"
#include "BeamAppearance.h"
#include "Bloom.h"
#include "Colors.h"
#include "CombatPlaybackExternals.h"
#include "CombatSpecialMoveVisualData.h"
#include "CrcString.h"
#include "CuiIoWin.h"
#include "GameScheduler.h"
#include "LightsaberAppearance.h"
#include "LightsaberAppearanceTemplate.h"
#include "LightsaberCollisionManager.h"
#include "LightsaberExternals.h"
#include "Object.h"
#include "ObjectAudioAdapter.h"
#include "RenderWorld.h"
#include "Shader.h"
#include "TimerObject.h"
#include "Watcher.h"

namespace
{
    // the hooks LightsaberExternals had before the binding (their defaults log UNIMPLEMENTED); used while BeamAppearance is not installed
    LightsaberExternals::Hooks s_previousLightsaberHooks = {};
    bool s_lightsabersInstalled = false;

    // the GameScheduler context of a queued special move effect (0xc bytes: Watcher<Object> vptr + target, then the effect id)
    struct SpecialMoveContext
    {
        SpecialMoveContext(Object *target, int effectId) : watcher(target), effectId(effectId) {}
        Watcher<Object> watcher;   // 0, +4 target
        int effectId;              // +8
    };

    // BladeTemplate::createAppearance -> new BeamAppearance(0, width, shader, VectorArgb::solidWhite)
    Appearance *createBladeAppearance(float width, Shader *shader)
    {
        if (!BeamAppearance::isInstalled())
        {
            // the special appearances of are not installed by this client yet (SetupClientObjectSpecial::installBeams, part of SetupClientObject)
            LightsaberExternals::unimplemented("BladeTemplate::createAppearance: BeamAppearance::install has not run in this client "
                                               "(SetupClientObjectSpecial is not wired into SetupClientObject); the lightsaber has no blade appearance");
            return s_previousLightsaberHooks.createBladeAppearance(width, shader);
        }
        return new BeamAppearance(0.0f, width, shader, VectorArgb::solidWhite);
    }

    // BeamAppearance::setLength on the blade appearance (always a BeamAppearance: createBladeAppearance made it)
    void setBladeLength(Appearance &blade, float length)
    {
        static_cast<BeamAppearance &>(blade).setLength(length);
    }

    // Audio::attachSound(soundTemplateName, object, hardpointName); the Object is handed over as its AudioObject adapter (game/audio)
    SoundId attachSound(const char *soundTemplateName, Object &object, const char *hardpointName)
    {
        return Audio::attachSound(soundTemplateName, ObjectAudio::adapterFor(&object), hardpointName);
    }

    void preSceneRender() { Bloom::preSceneRender(); }
    void postSceneRender() { Bloom::postSceneRender(); }
}

void CombatVisualsInstall::installLightsabersAndBloom(const ConfigFile &config)
{
    LightsaberAppearanceTemplate::install();
    LightsaberAppearance::install();
    LightsaberCollisionManager::install();
    Bloom::install(config);
    s_lightsabersInstalled = true;

    LightsaberExternals::Hooks &hooks = LightsaberExternals::hooks();
    s_previousLightsaberHooks = hooks;
    hooks.createBladeAppearance = &createBladeAppearance;
    hooks.setBladeLength = &setBladeLength;
    hooks.attachSound = &attachSound;
    // stopSound (Audio::stopSound) and playEvent / playEventOnObject (ClientEventManager) already are the original calls

    CuiIoWin::Services &services = CuiIoWin::services();
    services.preSceneRender = &preSceneRender;
    services.postSceneRender = &postSceneRender;
}

void CombatVisualsInstall::installSpecialMoveVisuals(const TreeFile &files)
{
    CombatSpecialMoveVisualData::setFileSystem(&files);
    CombatSpecialMoveVisualData::install("combat/special_move_visuals.iff");         // s_combat_special_move_visuals_iff_01869514
    CombatPlaybackExternals::hooks().queueSpecialMoveEffect = &CombatVisualsInstall::queueSpecialMoveEffect;
}

void CombatVisualsInstall::update(float elapsedTime)
{
    if (s_lightsabersInstalled && LightsaberCollisionManager::isInstalled())
        LightsaberCollisionManager::update(elapsedTime);
}

void CombatVisualsInstall::queueSpecialMoveEffect(Object &target, int effectId)
{
    if (!GameScheduler::isInstalled())
    {
        // the original dereferences the scheduler unchecked; SetupSharedGame installs it in every game run of this build
        CombatPlaybackExternals::unimplemented("queueSpecialMoveEffect: GameScheduler is not installed; no special move effect");
        return;
    }
    SpecialMoveContext *const context = new SpecialMoveContext(&target, effectId);
    GameScheduler::addCallback(&CombatVisualsInstall::setupSpecialMoveEffect, context, CombatPlaybackExternals::cs_specialMoveEffectDelay);   // 0.75 s
}

void CombatVisualsInstall::setupSpecialMoveEffect(const void *contextPointer)
{
    SpecialMoveContext *const context = static_cast<SpecialMoveContext *>(const_cast<void *>(contextPointer));
    Object *const target = context->watcher.getPointer();                             // [esi + 4]
    const int effectId = context->effectId;                                           // [esi + 8]
    // deviation: when the target is gone (je) the original leaks the context; the watcher is registered nowhere then, so freeing it has no
    // other effect
    delete context;                                                                   // ~Watcher (WatchedByList::remove), operator delete
    if (!target)
        return;

    const CrcString *name = nullptr;
    float value = 0.0f;
    if (!CombatSpecialMoveVisualData::lookup(effectId, name, value) || !name)
        return;
    // fld value; fcomp 0.0; fnstsw; test ah, 0x41; jnp skip -- C0 (less) and C3 (equal) are both set for a NaN, so a NaN lifetime
    // continues like a positive one; only value < 0 and value == 0 stop here
    const bool less = value < 0.0f;
    const bool equal = value == 0.0f;
    const bool unordered = value != value;
    if (!unordered && (less || equal))
        return;

    Appearance *const appearance = AppearanceTemplateList::createAppearance(name->getString());
    if (!appearance)
        return;
    if (!TimerObject::isInstalled())
    {
        // TimerObject::install belongs to SetupClientObject (SetupClientObjectSpecial::installBeforeDetail), not wired in this client yet
        CombatPlaybackExternals::unimplemented("setupSpecialMoveEffect: TimerObject::install has not run in this client; the special move appearance is dropped");
        delete appearance;
        return;
    }
    TimerObject *const timer = new TimerObject(value, false);
    RenderWorld::addObjectNotifications(*timer);
    timer->setAppearance(appearance);
    timer->attachToObject_p(target, true);
}
