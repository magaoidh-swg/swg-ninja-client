// FireProjectileActionTemplate.h -- playback action template for .pst tag "FIPR".
#ifndef SWG_CLIENT_GAME_PLAYBACK_FIREPROJECTILEACTIONTEMPLATE_H
#define SWG_CLIENT_GAME_PLAYBACK_FIREPROJECTILEACTIONTEMPLATE_H

#include "PlaybackActionTemplate.h"
#include "Tag.h"

class Iff;
class PlaybackScript;

class FireProjectileActionTemplate : public PlaybackActionTemplate
{
public:
    enum TargetMode
    {
        TM_normal = 0,                      // a hit is a hit and a miss is a miss, the target actor is the target (tracking projectile for hits)
        TM_animationTargetNoTrack = 1,      // the animation target is the target; the projectile never tracks
        TM_animationTargetTrackRicochet = 2,
        TM_animationTargetTrackReflect = 3,
        TM_animationTargetTrackReflectTarget = 4
    };

    static void install();
    static void remove();
    static PlaybackActionTemplate *create(Iff &iff);

    explicit FireProjectileActionTemplate(Iff &iff);
    virtual PlaybackAction *createPlaybackAction() const;
    virtual bool update(float deltaTime, PlaybackScript &script) const;
    virtual ~FireProjectileActionTemplate();

    // second constructor: used by FireSetupActionTemplate::update to build per-shot templates in code
    FireProjectileActionTemplate(bool hitSuccessful, int emittingActorIndex, int muzzleIndex, Tag projectileFilenameVariable, Tag projectileVelocityVariable,
                                 int targetActorIndex, int watcherActionIndex, int watcherActionThread, int targetMode, bool useEmitterTargetAsTargetActor);
    // vtable slot 4: builds the FireProjectileAction (through GamePlaybackServices::createFireProjectileAction) that plays this template for an animation notification
    // named `messageName`; the FireProjectileAction pool is "FireProjectileAction memoryBlockManager" (element 0x21c, created)
    virtual PlaybackAction *createFireProjectileAction(void *animationNotification, const char *messageName) const;
    // DebugFlag ClientGame/Combat/logProjectileCreationFailure, registered by install
    static void setLogProjectileCreationFailure(bool enable);
    static bool getLogProjectileCreationFailure();

    int getEmittingActorIndex() const { return m_emittingActorIndex; }
    Tag getHardpointNameVariable() const { return m_hardpointNameVariable; }
    Tag getProjectileFilenameVariable() const { return m_projectileFilenameVariable; }
    Tag getProjectileVelocityVariable() const { return m_projectileVelocityVariable; }
    int getTargetActorIndex() const { return m_targetActorIndex; }
    bool getHitSuccessful() const { return m_hitSuccessful; }
    int getWatcherActionIndex() const { return m_watcherActionIndex; }
    int getWatcherActionThread() const { return m_watcherActionThread; }
    int getMuzzleIndex() const { return m_muzzleIndex; }
    int getTargetMode() const { return m_targetMode; }
    bool getUseEmitterTargetAsTargetActor() const { return m_useEmitterTargetAsTargetActor; }

private:
    void load_0000(Iff &iff);

    FireProjectileActionTemplate(const FireProjectileActionTemplate &);
    FireProjectileActionTemplate &operator=(const FireProjectileActionTemplate &);

    int       m_emittingActorIndex;   // +0x8
    Tag       m_hardpointNameVariable;   // +0xc
    Tag       m_projectileFilenameVariable;   // +0x10
    Tag       m_projectileVelocityVariable;   // +0x14
    int       m_targetActorIndex;   // +0x18
    bool      m_hitSuccessful;   // +0x1c
    int       m_watcherActionIndex;   // +0x20
    int       m_watcherActionThread;   // +0x24
    int       m_muzzleIndex;   // +0x28
    int       m_targetMode;   // +0x2c
    bool      m_useEmitterTargetAsTargetActor;   // +0x30
};

#endif
