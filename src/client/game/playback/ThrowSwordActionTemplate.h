// ThrowSwordActionTemplate.h -- playback action template for .pst tag "THSW".
#ifndef SWG_CLIENT_GAME_PLAYBACK_THROWSWORDACTIONTEMPLATE_H
#define SWG_CLIENT_GAME_PLAYBACK_THROWSWORDACTIONTEMPLATE_H

#include "PlaybackActionTemplate.h"
#include "Tag.h"

#include <cstddef>

class Iff;

class ThrowSwordActionTemplate : public PlaybackActionTemplate
{
public:
    static void install();
    static void remove();
    static PlaybackActionTemplate *create(Iff &iff);
    static bool isInstalled();

    static void *operator new(size_t size);
    static void  operator delete(void *pointer);

    explicit ThrowSwordActionTemplate(Iff &iff);
    virtual PlaybackAction *createPlaybackAction() const;
    virtual ~ThrowSwordActionTemplate();

    int getAttackerActorIndex() const { return m_attackerActorIndex; }
    int getDefenderActorIndex() const { return m_defenderActorIndex; }
    Tag getHardpointNameVariable() const { return m_hardpointNameVariable; }
    Tag getYawRateVariable() const { return m_yawRateVariable; }
    Tag getThrowSpeedVariable() const { return m_throwSpeedVariable; }
    Tag getDamageVariable() const { return m_damageVariable; }
    Tag getMissExtentMultiplierVariable() const { return m_missExtentMultiplierVariable; }
    Tag getHitExtentMultiplierVariable() const { return m_hitExtentMultiplierVariable; }
    Tag getHitEventNameVariable() const { return m_hitEventNameVariable; }
    Tag getHitDefenderActionNameVariable() const { return m_hitDefenderActionNameVariable; }
    Tag getCatchTimeDurationVariable() const { return m_catchTimeDurationVariable; }
    Tag getCatchSwordActionNameVariable() const { return m_catchSwordActionNameVariable; }

private:
    void load_0000(Iff &iff);

    ThrowSwordActionTemplate(const ThrowSwordActionTemplate &);
    ThrowSwordActionTemplate &operator=(const ThrowSwordActionTemplate &);

    int       m_attackerActorIndex;   // +0x8
    int       m_defenderActorIndex;   // +0xc
    Tag       m_hardpointNameVariable;   // +0x10
    Tag       m_yawRateVariable;   // +0x14
    Tag       m_throwSpeedVariable;   // +0x18
    Tag       m_damageVariable;   // +0x1c
    Tag       m_missExtentMultiplierVariable;   // +0x20
    Tag       m_hitExtentMultiplierVariable;   // +0x24
    Tag       m_hitEventNameVariable;   // +0x28
    Tag       m_hitDefenderActionNameVariable;   // +0x2c
    Tag       m_catchTimeDurationVariable;   // +0x30
    Tag       m_catchSwordActionNameVariable;   // +0x34
};

#endif
