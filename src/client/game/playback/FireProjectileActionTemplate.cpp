// FireProjectileActionTemplate.cpp -- see FireProjectileActionTemplate.h.
#include "FireProjectileActionTemplate.h"

#include "ExitChain.h"
#include "GamePlaybackServices.h"
#include "Iff.h"
#include "PassthroughPlaybackAction.h"
#include "PlaybackScript.h"
#include "PlaybackScriptTemplate.h"
#include "UnreconstructedGameAction.h"

namespace
{
    const Tag TAG_FIPR = TAG_STR("FIPR");
    const Tag TAG_NONE = TAG_STR("NONE");
    const Tag TAG_INFO = TAG_STR("INFO");
    const Tag TAG_0000 = TAG_STR("0000");
    bool s_logProjectileCreationFailure = false;   // DebugFlag ClientGame/Combat/logProjectileCreationFailure
}

void FireProjectileActionTemplate::install()
{
    PlaybackScriptTemplate::registerActionTemplate(TAG_FIPR, create);
    ExitChain::add(remove, "FireProjectileActionTemplate", 0, false);
}

void FireProjectileActionTemplate::remove()
{
    PlaybackScriptTemplate::deregisterActionTemplate(TAG_FIPR);
}

void FireProjectileActionTemplate::setLogProjectileCreationFailure(bool enable) { s_logProjectileCreationFailure = enable; }
bool FireProjectileActionTemplate::getLogProjectileCreationFailure() { return s_logProjectileCreationFailure; }

PlaybackActionTemplate *FireProjectileActionTemplate::create(Iff &iff)
{
    return new FireProjectileActionTemplate(iff);
}

FireProjectileActionTemplate::FireProjectileActionTemplate(Iff &iff) : m_emittingActorIndex(-1), m_hardpointNameVariable(TAG_NONE), m_projectileFilenameVariable(TAG_NONE), m_projectileVelocityVariable(TAG_NONE), m_targetActorIndex(-1), m_hitSuccessful(false), m_watcherActionIndex(-1), m_watcherActionThread(0), m_muzzleIndex(0), m_targetMode(0), m_useEmitterTargetAsTargetActor(false)
{
    iff.enterForm(TAG_FIPR);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    iff.exitForm();
}

FireProjectileActionTemplate::~FireProjectileActionTemplate() {}

FireProjectileActionTemplate::FireProjectileActionTemplate(bool hitSuccessful, int emittingActorIndex, int muzzleIndex, Tag projectileFilenameVariable,
                                                           Tag projectileVelocityVariable, int targetActorIndex, int watcherActionIndex,
                                                           int watcherActionThread, int targetMode, bool useEmitterTargetAsTargetActor)
    : m_emittingActorIndex(emittingActorIndex), m_hardpointNameVariable(TAG_NONE), m_projectileFilenameVariable(projectileFilenameVariable),
      m_projectileVelocityVariable(projectileVelocityVariable), m_targetActorIndex(targetActorIndex), m_hitSuccessful(hitSuccessful),
      m_watcherActionIndex(watcherActionIndex), m_watcherActionThread(watcherActionThread), m_muzzleIndex(muzzleIndex), m_targetMode(targetMode),
      m_useEmitterTargetAsTargetActor(useEmitterTargetAsTargetActor)
{
}

// FireProjectileAction is allocated from its own manager and constructed with (template, notification, messageName)
PlaybackAction *FireProjectileActionTemplate::createFireProjectileAction(void *animationNotification, const char *messageName) const
{
    return GamePlaybackServices::createFireProjectileAction(*this, animationNotification, messageName);
}

PlaybackAction *FireProjectileActionTemplate::createPlaybackAction() const
{
    return new PassthroughPlaybackAction(*this);
}

bool FireProjectileActionTemplate::update(float deltaTime, PlaybackScript &script) const
{
    (void)deltaTime;
    (void)script;
    // builds a Projectile in the world from the emitter/target actors (hardpoint transforms, ClientWeaponObjectTemplate lookups
    // FireProjectileAction).  It reaches into object classes of other libraries, so it is delegated to the GamePlaybackServices hook.
    return GamePlaybackServices::fireProjectile(*this, script, deltaTime);
}

void FireProjectileActionTemplate::load_0000(Iff &iff)
{
    iff.enterForm(TAG_0000);
    iff.enterChunk(TAG_INFO);
    m_emittingActorIndex = iff.read_int16();
    m_hardpointNameVariable = iff.read_uint32();
    m_projectileFilenameVariable = iff.read_uint32();
    m_projectileVelocityVariable = iff.read_uint32();
    m_targetActorIndex = iff.read_int16();
    m_hitSuccessful = iff.read_uint8() != 0;
    m_watcherActionIndex = iff.read_int16();
    m_watcherActionThread = iff.read_int16();
    iff.exitChunk();
    iff.exitForm();
    // after the form is closed: a hit with a negative target actor index targets the animation target
    m_targetMode = (m_hitSuccessful && m_targetActorIndex < 0) ? TM_animationTargetNoTrack : TM_normal;
}
