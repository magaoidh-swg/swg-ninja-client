// CombatActionBindings.cpp -- see CombatActionBindings.h.
#include "CombatActionBindings.h"

#include "AppearanceTemplate.h"
#include "CallbackAnimationNotification.h"
#include "ClientObject.h"
#include "ClientCombatActionInfo.h"
#include "ClientCombatPlaybackManager.h"
#include "ClientTemplateExternals.h"
#include "ControllerPayloads.h"
#include "Fatal.h"
#include "NetworkIdManager.h"
#include "CombatFireHooks.h"
#include "CreatureObject.h"
#include "FireProjectileAction.h"
#include "FireProjectileActionTemplate.h"
#include "GamePlaybackServices.h"
#include "HardpointTargetAction.h"
#include "HardpointTargetActionTemplate.h"
#include "NonTrackingProjectile.h"
#include "PlayParticleSystemAction.h"
#include "PlayParticleSystemActionTemplate.h"
#include "PlaySkeletalAnimationAction.h"
#include "PlaySkeletalAnimationActionTemplate.h"
#include "TemporaryAttachedObjectAction.h"
#include "TemporaryAttachedObjectActionTemplate.h"
#include "ThrowSwordAction.h"
#include "ThrowSwordActionTemplate.h"
#include "TrackingProjectile.h"
#include "UseLightningAction.h"
#include "UseLightningActionTemplate.h"
// the remaining ground combat actions
#include "AlignToHardpointAction.h"
#include "AlignToHardpointActionTemplate.h"
#include "ArcTargetAction.h"
#include "ArcTargetActionTemplate.h"
#include "ChangeScaleAction.h"
#include "ChangeScaleActionTemplate.h"
#include "FaceTargetAction.h"
#include "FaceTargetActionTemplate.h"
#include "GrenadeLobAction.h"
#include "GrenadeLobActionTemplate.h"
#include "HomingTargetAction.h"
#include "HomingTargetActionTemplate.h"
#include "StartTrailsAction.h"
#include "StartTrailsActionTemplate.h"
#include "WaitForBoltAction.h"
#include "WaitForBoltActionTemplate.h"

namespace
{
    bool s_installed = false;
    GamePlaybackServices::Hooks s_previousHooks = {};

    PlaybackAction *createPlaySkeletalAnimationAction(const PlaybackActionTemplate &t)
    {
        return new PlaySkeletalAnimationAction(static_cast<const PlaySkeletalAnimationActionTemplate &>(t));
    }
    PlaybackAction *createPlayParticleSystemAction(const PlaybackActionTemplate &t)
    {
        return new PlayParticleSystemAction(static_cast<const PlayParticleSystemActionTemplate &>(t));
    }
    PlaybackAction *createHardpointTargetAction(const PlaybackActionTemplate &t)
    {
        return new HardpointTargetAction(static_cast<const HardpointTargetActionTemplate &>(t));
    }
    PlaybackAction *createUseLightningAction(const PlaybackActionTemplate &t)
    {
        return new UseLightningAction(static_cast<const UseLightningActionTemplate &>(t));
    }
    PlaybackAction *createThrowSwordAction(const PlaybackActionTemplate &t)
    {
        return new ThrowSwordAction(static_cast<const ThrowSwordActionTemplate &>(t));
    }
    PlaybackAction *createTemporaryAttachedObjectAction(const PlaybackActionTemplate &t)
    {
        return new TemporaryAttachedObjectAction(static_cast<const TemporaryAttachedObjectActionTemplate &>(t));
    }
    // the factories below name the template's createPlaybackAction address / the action constructor
    PlaybackAction *createGrenadeLobAction(const PlaybackActionTemplate &t)
    {
        return new GrenadeLobAction(static_cast<const GrenadeLobActionTemplate &>(t));
    }
    PlaybackAction *createHomingTargetAction(const PlaybackActionTemplate &t)
    {
        return new HomingTargetAction(static_cast<const HomingTargetActionTemplate &>(t));
    }
    PlaybackAction *createWaitForBoltAction(const PlaybackActionTemplate &t)
    {
        return new WaitForBoltAction(static_cast<const WaitForBoltActionTemplate &>(t));
    }
    PlaybackAction *createFaceTargetAction(const PlaybackActionTemplate &t)
    {
        return new FaceTargetAction(static_cast<const FaceTargetActionTemplate &>(t));
    }
    PlaybackAction *createChangeScaleAction(const PlaybackActionTemplate &t)
    {
        return new ChangeScaleAction(static_cast<const ChangeScaleActionTemplate &>(t));
    }
    PlaybackAction *createArcTargetAction(const PlaybackActionTemplate &t)
    {
        return new ArcTargetAction(static_cast<const ArcTargetActionTemplate &>(t));
    }
    PlaybackAction *createAlignToHardpointAction(const PlaybackActionTemplate &t)
    {
        return new AlignToHardpointAction(static_cast<const AlignToHardpointActionTemplate &>(t));
    }
    PlaybackAction *createStartTrailsAction(const PlaybackActionTemplate &t)
    {
        return new StartTrailsAction(static_cast<const StartTrailsActionTemplate &>(t));
    }
    // StopTrailsActionTemplate::update -> StartTrailsAction::stopTrails.  The original casts the action at (thread, index) without a check; a script
    // whose action there is not a StartTrails action is ignored here.
    void stopTrails(PlaybackAction &action)
    {
        if (StartTrailsAction *const startTrailsAction = dynamic_cast<StartTrailsAction *>(&action))
            startTrailsAction->stopTrails();
    }

    PlaybackAction *createFireProjectileAction(const FireProjectileActionTemplate &t, void *animationNotification, const char *messageName)
    {
        return new FireProjectileAction(t, static_cast<CallbackAnimationNotification *>(animationNotification), messageName);
    }

    // the CreatureObject side of the posture / scale seams
    bool setCreaturePosture(Object &object, int posture)
    {
        CreatureObject *const creature = dynamic_cast<CreatureObject *>(&object);
        if (!creature)
            return false;
        creature->setVisualPosture(static_cast<uint8_t>(posture));
        return true;
    }
    bool getCreatureScaleFactor(Object &object, float &scaleFactor)
    {
        ClientObject *const clientObject = object.asClientObject();
        CreatureObject *const creature = clientObject ? clientObject->asCreatureObject() : nullptr;
        if (!creature)
            return false;
        scaleFactor = creature->getScaleFactor();
        return true;
    }

    // ClientWeaponObjectTemplate::createProjectile -> the constructors
    Object *createNonTrackingProjectile(const AppearanceTemplate *appearanceTemplate, const ClientTemplateExternals::ProjectileEffectTemplates &effects)
    {
        const ClientEffectTemplate *const missEffects[NonTrackingProjectile::cms_effectCount] =
            { effects.missHitWater, effects.missHitTerrain, effects.missHitCreature, effects.missHitMetal, effects.missHitStone, effects.missHitWood, effects.missHitOther };
        return new NonTrackingProjectile(appearanceTemplate, effects.fire, effects.missHitNothing, missEffects);
    }
    Object *createTrackingProjectile(const AppearanceTemplate *appearanceTemplate, const ClientTemplateExternals::ProjectileEffectTemplates &effects)
    {
        const ClientEffectTemplate *const hitEffects[TrackingProjectile::cms_effectCount] =
            { effects.hitCreature, effects.hitMetal, effects.hitStone, effects.hitWood, effects.hitOther };
        return new TrackingProjectile(appearanceTemplate, effects.fire, effects.missHitNothing, hitEffects);
    }
}

void CombatActionBindings::install()
{
    if (s_installed)
        return;
    s_installed = true;

    PlaySkeletalAnimationAction::install();
    UseLightningAction::install();
    ThrowSwordAction::install();
    NonTrackingProjectile::install();
    TrackingProjectile::install();

    GamePlaybackServices::setActionFactory(GamePlaybackServices::AK_playSkeletalAnimation, &createPlaySkeletalAnimationAction);
    GamePlaybackServices::setActionFactory(GamePlaybackServices::AK_playParticleSystem, &createPlayParticleSystemAction);
    GamePlaybackServices::setActionFactory(GamePlaybackServices::AK_hardpointTarget, &createHardpointTargetAction);
    GamePlaybackServices::setActionFactory(GamePlaybackServices::AK_useLightning, &createUseLightningAction);
    GamePlaybackServices::setActionFactory(GamePlaybackServices::AK_throwSword, &createThrowSwordAction);
    GamePlaybackServices::setActionFactory(GamePlaybackServices::AK_temporaryAttachedObject, &createTemporaryAttachedObjectAction);
    GamePlaybackServices::setFireProjectileFactory(&createFireProjectileAction);
    GamePlaybackServices::setActionFactory(GamePlaybackServices::AK_grenadeLob, &createGrenadeLobAction);
    GamePlaybackServices::setActionFactory(GamePlaybackServices::AK_homingTarget, &createHomingTargetAction);
    GamePlaybackServices::setActionFactory(GamePlaybackServices::AK_waitForBolt, &createWaitForBoltAction);
    GamePlaybackServices::setActionFactory(GamePlaybackServices::AK_faceTarget, &createFaceTargetAction);
    GamePlaybackServices::setActionFactory(GamePlaybackServices::AK_changeScale, &createChangeScaleAction);
    GamePlaybackServices::setActionFactory(GamePlaybackServices::AK_arcTarget, &createArcTargetAction);
    GamePlaybackServices::setActionFactory(GamePlaybackServices::AK_alignToHardpoint, &createAlignToHardpointAction);
    GamePlaybackServices::setActionFactory(GamePlaybackServices::AK_startTrails, &createStartTrailsAction);

    s_previousHooks = GamePlaybackServices::getHooks();
    GamePlaybackServices::Hooks hooks = s_previousHooks;
    hooks.fireProjectile = &CombatFireHooks::fireProjectileUpdate;
    hooks.fireSetup = &CombatFireHooks::fireSetupUpdate;
    hooks.cloneWeapon = &CombatFireHooks::cloneWeaponUpdate;
    hooks.setCreaturePosture = &setCreaturePosture;
    hooks.getCreatureScaleFactor = &getCreatureScaleFactor;
    hooks.stopTrails = &stopTrails;
    GamePlaybackServices::setHooks(hooks);

    ClientTemplateExternals::Hooks &templateHooks = ClientTemplateExternals::hooks();
    templateHooks.createNonTrackingProjectile = &createNonTrackingProjectile;
    templateHooks.createTrackingProjectile = &createTrackingProjectile;
}

void CombatActionBindings::remove()
{
    if (!s_installed)
        return;
    s_installed = false;
    GamePlaybackServices::clearActionFactories();
    GamePlaybackServices::setHooks(s_previousHooks);
    ClientTemplateExternals::resetHooks();
}

bool CombatActionBindings::isInstalled() { return s_installed; }

void CombatActionBindings::receiveCombatAction(const CombatActionData &data)
{
    if (data.defenders.size() > 1)
    {
        Warning("Ignoring combat action, currently only 1 defender is supported (%d)", static_cast<int>(data.defenders.size()));
        return;
    }
    Object *const attacker = NetworkIdManager::getObjectById(NetworkId(data.attacker));
    if (!attacker)
        return;
    Object *const weapon = NetworkIdManager::getObjectById(NetworkId(data.weapon));
    Object *defender = nullptr;
    int defenderPostureEnd = 0;
    int defenderDefense = 0;
    int defenderClientEffectId = 0;
    if (!data.defenders.empty())
    {
        const CombatActionData::Defender &d = data.defenders.front();
        defender = NetworkIdManager::getObjectById(NetworkId(d.id));
        defenderPostureEnd = static_cast<int>(static_cast<signed char>(d.endPosture));
        defenderDefense = d.defense;
        defenderClientEffectId = d.clientEffectId;
    }
    const ClientCombatActionInfo info(attacker, weapon, static_cast<int>(static_cast<signed char>(data.endPosture)), data.trailBits, data.clientEffectId, data.actionId,
                                      defender, defenderPostureEnd, static_cast<ClientCombatActionInfo::DefenderDefense>(defenderDefense), defenderClientEffectId);
    ClientCombatPlaybackManager::handleCombatAction(info);
}
