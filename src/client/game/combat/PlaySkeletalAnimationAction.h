// PlaySkeletalAnimationAction.h -- the runtime action of the "PSKA" playback action template: plays an animation action (attack, hit reaction, emote) on the
// skeletal appearance of a script actor and keeps the script thread waiting until the animation has completed.
//
#ifndef SWG_CLIENT_GAME_COMBAT_PLAYSKELETALANIMATIONACTION_H
#define SWG_CLIENT_GAME_COMBAT_PLAYSKELETALANIMATIONACTION_H

#include "PlaybackAction.h"

class CallbackAnimationNotification;
class CreatureObject;
class Object;
class PlaySkeletalAnimationActionTemplate;
class SkeletalAppearance2;

class PlaySkeletalAnimationAction : public PlaybackAction
{
public:
    static void install();

    explicit PlaySkeletalAnimationAction(const PlaySkeletalAnimationActionTemplate &actionTemplate);
    virtual ~PlaySkeletalAnimationAction();

    virtual void cleanup(PlaybackScript &script);
    virtual bool update(float deltaTime, PlaybackScript &script);

    CallbackAnimationNotification *fetchNotification();           // the caller releases

    // test support
    bool isInitialized() const { return m_initialized; }
    int  getAnimationId() const { return m_animationId; }
    bool getAnimationIsAdd() const { return m_animationIsAdd; }

    // the mount the riding creature sits on (null when the object is not a creature riding a mount)
    static CreatureObject *getMountForObject(Object &potentialRider);
    // the yaw of the mount facing target: -45 degrees in radians as the static initialiser computes it (degrees * PI/180 in float)
    static float getMountCombatYawAdjustment();

private:
    PlaySkeletalAnimationAction(const PlaySkeletalAnimationAction &);
    PlaySkeletalAnimationAction &operator=(const PlaySkeletalAnimationAction &);

    const PlaySkeletalAnimationActionTemplate &getOurTemplate() const;
    static SkeletalAppearance2 *getActorAppearance(PlaybackScript &script, int actorIndex);
    bool initialize(PlaybackScript &script);
    static void handlePostureChange(Object &actor, int newPosture, bool skipTraversal);
    static void makeMountOrientForCombatAsNecessary(PlaybackScript &script, const PlaySkeletalAnimationActionTemplate &actionTemplate, Object &riderObject, CreatureObject &mountObject);

    bool m_initialized;                                           // +8
    int  m_animationId;                                           // +0xc
    bool m_animationIsAdd;                                        // +0x10
    CallbackAnimationNotification *m_notification;                // +0x14
};

#endif
