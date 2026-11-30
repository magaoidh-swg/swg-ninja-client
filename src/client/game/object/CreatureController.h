// CreatureController.h -- the controller of a CreatureObject: turns the creature towards a target, keeps it on the ground and aligned with the terrain,
// forwards the posture / attitude / mood requests of the local player to the server and feeds the animation state of the skeletal appearance.  Base of
// RemoteCreatureController (other creatures) and PlayerCreatureController (the local player, not part of this package).
//
#ifndef SWG_CLIENT_GAME_OBJECT_CREATURECONTROLLER_H
#define SWG_CLIENT_GAME_OBJECT_CREATURECONTROLLER_H

#include "AnimationStateNameId.h"
#include "ClientController.h"
#include "FastAlters.h"   // FastAlters::TerrainHeightReuse
#include "Vector.h"
#include "Watcher.h"

class AnimationNotification;
class AnimationStatePath;
class CrcLowerString;
class CreatureObject;
class SkeletalAppearance2;

class CreatureController : public ClientController
{
    friend struct CreatureControllerTestAccess;   // tests/creatureVisuals
public:
    explicit CreatureController(Object *newOwner);
    virtual ~CreatureController();

    static void install();                               // 0x638...: the command crc statics and the exit chain "CreatureController::install"
    static void remove();

    virtual void handleMessage(int message, float value, const MessageQueue::Data *data, uint32_t flags);
    virtual float getTransformSendSpeed() const;
    virtual void setServerSnapDuration(float seconds);
    virtual bool isMoving() const;
    virtual void slot15(float);
    virtual float getTargetSpeed() const;

    CreatureObject *getCreatureOwner() const;
    bool isAnimationValid() const { return m_animationValid; }                       // 0x14
    bool getGroundFlag() const { return m_groundFlag; }
    bool getPreviousAimFlag() const { return m_previousAimFlag; }
    int getTransitionState() const { return m_transitionState; }
    bool hasTurnTarget() const { return m_hasTurnTarget; }
    void setTurnTarget(const Vector &worldPosition);
    void setPostureRequested(bool requested) { m_postureRequested = requested; }
    bool isPostureRequested() const { return m_postureRequested; }

    // the requests of the local player (they go to the server as commands)
    static void requestPosture(uint8_t posture);                                     // stand / kneel / prone / sit
    static void requestAttitude(int8_t attitude);                                    // combatAttitudeEvasive / Neutral / Aggressive
    static void requestMood(unsigned mood);                                          // "setMoodInternal" with the mood as text
    void updatePostureRequest();
    void setLookAtTarget(const NetworkId &target);                                   // TargetUpdate controller message 0x126, flags 0x83

    // ---- the animation drive (CreatureAnimation.cpp) ---------------------------------------------------------------------------------------------
    // static initialisers (the animation state names) and the config flags / priorities it reads
    static void installAnimationNames();
    // binds the SkeletalAppearanceHooks seam of ActionGeneratorSkeletalAnimation::alterSingleCycle (the idle actions): template flag
    // TransformAnimationResolver::playAction on the resolver at appearance + 0x68, Graphics::getFrameNumber
    static void installSkeletalAppearanceHooks();
    static bool getLogAnimationStatePathActivity();
    static void setLogAnimationStatePathActivity(bool enable);
    static int getLocomotionPriority();

    // called by CreatureObject::endBaselines: jump the skeletal appearance to the state of the posture
    void setAnimationPosture(int posture, bool skipTraversal, bool skipWithDelay);
    // the animation state of the held item (CreatureObject::updateHeldItem): a token sets the extra animation token, NULL clears the flag (the token is kept)
    void setHeldItemState(const AnimationStateNameId *token);
    // the aimed / combat visuals flag of the last frame
    bool areVisualsInCombat() const { return m_previousAimFlag; }
    // the animation state path of the skeletal appearance's current state (+0x18; null until the first animation update)
    const AnimationStatePath *getCurrentAnimationStatePath() const { return m_currentStatePath; }
    // the object the creature looks at / aims at (the override of the player controller, the attack target of its combat script, else its first defender) and
    // whether one exists; the projectile code of FireProjectileActionTemplate asks it for the animation target
    void getAnimationLookAtTarget(Object *&target, bool &flag) const { getLookAtTarget(target, flag); }
    // the one-frame look-at override of the player controller (+0x28 watcher, +0x2c flag): consumed (cleared) by the next realAlter
    void setLookAtOverride(Object *target, bool flag);
    // Game range; installed with LookAtTransformModifier::setAllowLookAtTargetFunction by Game::install: may the head of this skeletal appearance turn
    // towards its target?  Not for incapacitated / dead creatures, not in the combat animation state, not towards the mount the local player rides, only for targets in
    // front of the creature (inside the field of view of 160 degrees)
    static bool allowLookAtTarget(const SkeletalAppearance2 &lookerAppearance);
    // the primary play-once animation track is active and its locomotion priority is at least the primary loop's (and the locomotion priority when `strict`)
    bool isLocomotionBlockedByAction(bool strict) const;
    // the transition target (a watched object the creature turns towards while an action plays)
    // no function table entry: play the action `actionName` on the skeletal appearance and watch `target` as the transition target; the controller
    // reports the animation id / add flag of the primary track in the out arguments
    void playActionTowardsTarget(const CrcLowerString &actionName, Object *target, int &animationId, bool &animationIsAdd, AnimationNotification *notification);
    void clearTransitionTarget();

protected:
    virtual float realAlter(float time);

    // the first defender of the owner as the object to look at (and whether one exists)
    void getFirstDefender(Object *&object, bool &exists) const;
    // the ground below the owner (terrain / floor); false when it cannot be determined
    bool getGroundInfo(bool &onTerrain, float &height, bool &swimming, float &groundHeight, float &waterHeight, Vector &normal) const;
    // the turn direction state for the animation (-1, 0, 1) from the change of the owner's heading
    void updateTurnState(float time);

    void initializeAnimationValidity();
    void buildAnimationStatePath(CreatureObject &creature, AnimationStatePath &path, bool aimed, int postureOverride) const;
    void updateAnimationState(bool aimed);
    void updateAnimationTarget(Object *target);
    void applyAnimationLocomotion(float time);
    void getLookAtTarget(Object *&target, bool &flag) const;
    void getLookAtTargetSource(Object *&target, bool &flag) const;
    void updateCombatVisuals(bool inCombat);
    void checkTransitionTarget();
    SkeletalAppearance2 *getSkeletalAppearance() const;
    void releaseLookAtOverride();

    bool m_animationValid;           // +0x14
    bool m_firstAlterDone;           // +0x15
    AnimationStatePath *m_currentStatePath;    // +0x18
    AnimationStatePath *m_previousStatePath;   // +0x1c
    bool m_hasExtraAnimationToken;   // +0x20
    AnimationStateNameId m_extraAnimationToken;   // *(+0x24), -1 (the original keeps a pointer to a heap int)
    Watcher<Object> *m_lookAtOverrideWatcher;   // +0x28 (NULL until a look-at override is set)
    bool m_targetFlag;               // +0x2c
    bool m_postureRequested;         // +0x2d
    bool m_hasTurnTarget;            // +0x2e
    Vector m_turnTarget;             // +0x30
    float m_lastYaw;                 // +0x3c
    int m_turnDirection;             // +0x40
    float m_turnTimer;               // +0x44
    bool m_turnLogicDisabled;        // +0x48
    bool m_hasTransitionTarget;      // +0x49
    Watcher<Object> *m_transitionWatcher;       // +0x4c (always allocated)
    int m_transitionState;           // +0x50
    bool m_flag54;                   // +0x54
    bool m_groundFlag;               // +0x55
    bool m_previousAimFlag;          // +0x56

    // improvement ([ClientImprovements] fastObjectWork; not in the original): the terrain chunk's last answer for this creature's ground (getGroundInfo ->
    // CreatureBuildingExternals::getCreatureGroundInfoReusing -> TerrainObject::getHeightReusing); used and written only with the switch on
    mutable FastAlters::TerrainHeightReuse m_groundReuse;

private:
    CreatureController(const CreatureController &);
    CreatureController &operator=(const CreatureController &);
};

#endif
