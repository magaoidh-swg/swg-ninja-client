// GamePlaybackServices.h -- the seam between the playback action templates and the object layer (creatures, weapons, turrets, appearances).
//
// Several playback action templates do their work in update() by reaching into classes that are not part of the playback package: CreatureObject
// (posture), InstallationObject/TurretObject, StartTrailsAction, Projectile / weapon object templates, the skeletal appearance's hardpoints...
// Those classes belong to the object / appearance packages.  Everything the playback code needs from them goes through this table of function
// pointers; the binding code (CombatActionBindings, FireTurretBinding) installs the real implementations.  Until a hook is installed the corresponding call logs
// "UNIMPLEMENTED GamePlaybackServices::<name> (original 0x....)" once and takes the documented "nothing happened" return value -- it does NOT
// pretend the action succeeded.
#ifndef SWG_CLIENT_GAME_PLAYBACK_GAMEPLAYBACKSERVICES_H
#define SWG_CLIENT_GAME_PLAYBACK_GAMEPLAYBACKSERVICES_H

class Object;
class PlaybackAction;
class PlaybackScript;
class FireProjectileActionTemplate;
class FireSetupActionTemplate;
class CloneWeaponActionTemplate;
class PlaybackActionTemplate;

namespace GamePlaybackServices
{
    enum TurretFireResult
    {
        TFR_notInstallation,   // the actor is not an InstallationObject (or there is none)
        TFR_noTurret,          // an installation without a TurretObject child, or the turret has no defender to shoot at
        TFR_fired
    };

    // The runtime PlaybackAction classes of the game action templates (the swg_client_game_combat_actions library installs them).  The templates'
    // createPlaybackAction() asks createGameAction(); without a factory the UnreconstructedGameAction stand-in is returned (it logs UNIMPLEMENTED and finishes).
    enum ActionKind
    {
        AK_playSkeletalAnimation,
        AK_playParticleSystem,
        AK_hardpointTarget,
        AK_fireProjectile,
        AK_useLightning,
        AK_throwSword,
        AK_temporaryAttachedObject,
        // the remaining ground combat actions (the swg_client_game_combat_actions library binds them as well)
        AK_grenadeLob,           // GrenadeLobAction  ctor (template)
        AK_homingTarget,         // HomingTargetAction  ctor (template)
        AK_waitForBolt,          // WaitForBoltAction  ctor (template)
        AK_faceTarget,           // FaceTargetAction  ctor (template)
        AK_changeScale,          // ChangeScaleAction  ctor (template)
        AK_arcTarget,            // ArcTargetAction  ctor (template)
        AK_alignToHardpoint,     // AlignToHardpointAction  ctor (template)
        AK_startTrails,          // StartTrailsAction  ctor (template)
        AK_count
    };
    typedef PlaybackAction *(*ActionFactory)(const PlaybackActionTemplate &actionTemplate);
    // the FireProjectileAction built for an animation message (FireProjectileActionTemplate vtable slot 4)
    typedef PlaybackAction *(*FireProjectileFactory)(const FireProjectileActionTemplate &actionTemplate, void *animationNotification, const char *messageName);

    struct Hooks
    {
        // StartTrailsAction::stopTrails(action)
        void (*stopTrails)(PlaybackAction &startTrailsAction);
        // dynamic_cast<CreatureObject*>(object)->setPosture(posture); returns false when `object` is not a CreatureObject
        bool (*setCreaturePosture)(Object &object, int posture);
        // FireTurretActionTemplate::update body: scans the installation's child objects for a TurretObject, fires it at the
        // defender and returns the fired object for the WatcherAction
        TurretFireResult (*fireTurret)(Object &attacker, Object *defender, bool isHit, Object *&firedObject, bool &needsDefender);
        // object->asClientObject()->asCreatureObject()->getScaleFactor();
        // returns false when `object` is not a CreatureObject
        bool (*getCreatureScaleFactor)(Object &object, float &scaleFactor);
        // FireProjectileActionTemplate::update, FireSetupActionTemplate::update, CloneWeaponActionTemplate::update
        bool (*fireProjectile)(const FireProjectileActionTemplate &actionTemplate, PlaybackScript &script, float deltaTime);
        bool (*fireSetup)(const FireSetupActionTemplate &actionTemplate, PlaybackScript &script, float deltaTime);
        bool (*cloneWeapon)(const CloneWeaponActionTemplate &actionTemplate, PlaybackScript &script, float deltaTime);
    };

    void setActionFactory(ActionKind kind, ActionFactory factory);        // null restores the UnreconstructedGameAction stand-in
    void setFireProjectileFactory(FireProjectileFactory factory);
    void clearActionFactories();
    // the factory's action, or the UnreconstructedGameAction stand-in `className` / `originalConstructor` when no factory is installed
    PlaybackAction *createGameAction(ActionKind kind, const PlaybackActionTemplate &actionTemplate, const char *className, unsigned originalConstructor);
    PlaybackAction *createFireProjectileAction(const FireProjectileActionTemplate &actionTemplate, void *animationNotification, const char *messageName);

    const Hooks &getHooks();                  // the installed table (a null member = the UNIMPLEMENTED fallback)
    void setHooks(const Hooks &hooks);        // installs the table (copied); a null member keeps the UNIMPLEMENTED fallback
    void clearHooks();
    int  getUnimplementedCallCount();         // number of calls that fell back (test support)

    // wrappers used by the templates
    void             stopTrails(PlaybackAction &startTrailsAction);
    bool             setCreaturePosture(Object &object, int posture);
    bool             getCreatureScaleFactor(Object &object, float &scaleFactor);
    TurretFireResult fireTurret(Object &attacker, Object *defender, bool isHit, Object *&firedObject, bool &needsDefender);
    bool             fireProjectile(const FireProjectileActionTemplate &actionTemplate, PlaybackScript &script, float deltaTime);
    bool             fireSetup(const FireSetupActionTemplate &actionTemplate, PlaybackScript &script, float deltaTime);
    bool             cloneWeapon(const CloneWeaponActionTemplate &actionTemplate, PlaybackScript &script, float deltaTime);

    // logs "UNIMPLEMENTED <what> (original <address>)" once per distinct text and counts the call
    void             reportUnimplemented(const char *what, unsigned originalAddress);
}

#endif
