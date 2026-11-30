// CombatActionBindings.h -- installs the runtime combat playback actions into the seams of the playback and template libraries:
//   * GamePlaybackServices::setActionFactory for PlaySkeletalAnimationAction, PlayParticleSystemAction, HardpointTargetAction, UseLightningAction, ThrowSwordAction,
//     TemporaryAttachedObjectAction and the FireProjectileAction factory (the templates return UnreconstructedGameAction without them), GrenadeLobAction,
//     HomingTargetAction, WaitForBoltAction, FaceTargetAction, ChangeScaleAction, ArcTargetAction, AlignToHardpointAction, StartTrailsAction and the stopTrails hook
// of StopTrailsActionTemplate (FireTurretActionTemplate's turret hook is bound by FireTurretBinding)
//   * the GamePlaybackServices hooks fireProjectile, fireSetup, cloneWeapon, setCreaturePosture and getCreatureScaleFactor
//   * the ClientTemplateExternals hooks that create the NonTrackingProjectile and TrackingProjectile of a weapon template
//   * the install steps of the action classes (PlaySkeletalAnimationAction::install, UseLightningAction::install, ...).
// The original runs the install steps inside the SetupClientGame sequence next to the other playback steps (GamePlaybackScript::install ...); SetupClientGame calls
// CombatActionBindings::install() right after SetupClientGamePlayback::install.
#ifndef SWG_CLIENT_GAME_COMBAT_COMBATACTIONBINDINGS_H
#define SWG_CLIENT_GAME_COMBAT_COMBATACTIONBINDINGS_H

struct CombatActionData;

namespace CombatActionBindings
{
    // ClientController::handleMessage case 0xcc ->: the MessageQueueCombatAction (the attacker's action, its weapon and the defender's reaction) becomes a
    // ClientCombatActionInfo for ClientCombatPlaybackManager::handleCombatAction, which picks and starts the playback script.  More than one defender is ignored
    // with a warning (the original supports one); an unknown attacker drops the message.
    void receiveCombatAction(const CombatActionData &data);

    void install();            // idempotent
    void remove();             // restores the UnreconstructedGameAction stand-ins and the logging defaults of the seams
    bool isInstalled();
}

#endif
