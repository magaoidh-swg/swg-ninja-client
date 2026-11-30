// ThrowSwordAction.h -- the runtime action of the "THSW" playback action template: the attacker throws the sword in his hand at the defender, it spins to the target (a
// TrackingDynamics), hits or misses, flies back to the attacker's hand and is caught again.
//
#ifndef SWG_CLIENT_GAME_COMBAT_THROWSWORDACTION_H
#define SWG_CLIENT_GAME_COMBAT_THROWSWORDACTION_H

#include "CrcStrings.h"
#include "PlaybackAction.h"
#include "Watcher.h"

class Object;
class ThrowSwordActionTemplate;

class ThrowSwordAction : public PlaybackAction
{
public:
    static void install();

    explicit ThrowSwordAction(const ThrowSwordActionTemplate &actionTemplate);
    virtual ~ThrowSwordAction();

    virtual void cleanup(PlaybackScript &script);
    virtual bool update(float deltaTime, PlaybackScript &script);

    // test support
    bool    isStarted() const { return m_started; }
    bool    isHit() const { return m_hit; }
    bool    isFlyingOut() const { return m_flyingOut; }
    bool    isCatchStarted() const { return m_catchStarted; }
    Object *getSwordObject() const { return m_swordObject.getPointer(); }
    float   getHitDistanceSquared() const { return m_hitDistanceSquared; }
    float   getCatchDistanceSquared() const { return m_catchDistanceSquared; }
    float   getFinishDistanceSquared() const { return m_finishDistanceSquared; }

private:
    ThrowSwordAction(const ThrowSwordAction &);
    ThrowSwordAction &operator=(const ThrowSwordAction &);

    const ThrowSwordActionTemplate &getOurTemplate() const;
    bool initialize(PlaybackScript &script);
    void handleHit(PlaybackScript &script);
    void playCatchAnimation(PlaybackScript &script);
    bool isCloseEnough(float thresholdSquared) const;               // true without a sword

    bool               m_started;                 // +8
    bool               m_hit;                     // +9
    TemporaryCrcString m_hardpointName;           // +0xc
    bool               m_flyingOut;               // +0x214
    bool               m_catchStarted;            // +0x215
    Watcher<Object>    m_attackerHardpointObject; // +0x218
    Watcher<Object>    m_defenderHardpointObject; // +0x220
    Watcher<Object>    m_swordObject;             // +0x228
    float              m_hitDistanceSquared;      // +0x230
    float              m_catchDistanceSquared;    // +0x234
    float              m_finishDistanceSquared;   // +0x238
};

#endif
