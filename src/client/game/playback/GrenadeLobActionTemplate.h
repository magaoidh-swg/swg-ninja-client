// GrenadeLobActionTemplate.h -- playback action template for .pst tag "GRLB".
#ifndef SWG_CLIENT_GAME_PLAYBACK_GRENADELOBACTIONTEMPLATE_H
#define SWG_CLIENT_GAME_PLAYBACK_GRENADELOBACTIONTEMPLATE_H

#include "PlaybackActionTemplate.h"
#include "Tag.h"

class CrcLowerString;
class Iff;
class PlaybackScript;

class GrenadeLobActionTemplate : public PlaybackActionTemplate
{
public:
    static void install();
    static void remove();
    static PlaybackActionTemplate *create(Iff &iff);
    static bool isInstalled();

    explicit GrenadeLobActionTemplate(Iff &iff);
    virtual PlaybackAction *createPlaybackAction() const;
    virtual ~GrenadeLobActionTemplate();

    // the hardpoint the grenade hangs on (the script's string variable getHardpointNameVariable); false when the script lacks it
    bool getHardpointName(const PlaybackScript &script, CrcLowerString &hardpointName) const;

    int getAttackerActorIndex() const { return m_attackerActorIndex; }
    int getDefenderActorIndex() const { return m_defenderActorIndex; }
    Tag getHardpointNameVariable() const { return m_hardpointNameVariable; }
    Tag getGravitationalForceVariable() const { return m_gravitationalForceVariable; }
    Tag getAirTimeVariable() const { return m_airTimeVariable; }
    Tag getSitTimeVariable() const { return m_sitTimeVariable; }
    Tag getIsHitVariable() const { return m_isHitVariable; }
    int getThrowAnimationThreadIndex() const { return m_throwAnimationThreadIndex; }
    int getThrowAnimationActionIndex() const { return m_throwAnimationActionIndex; }
    Tag getThrowAnimationMessageNameVariable() const { return m_throwAnimationMessageNameVariable; }

private:
    void load_0000(Iff &iff);
    void load_0001(Iff &iff);

    GrenadeLobActionTemplate(const GrenadeLobActionTemplate &);
    GrenadeLobActionTemplate &operator=(const GrenadeLobActionTemplate &);

    int       m_attackerActorIndex;   // +0x8
    int       m_defenderActorIndex;   // +0xc
    Tag       m_hardpointNameVariable;   // +0x10
    Tag       m_gravitationalForceVariable;   // +0x14
    Tag       m_airTimeVariable;   // +0x18
    Tag       m_sitTimeVariable;   // +0x1c
    Tag       m_isHitVariable;   // +0x20
    int       m_throwAnimationThreadIndex;   // +0x24
    int       m_throwAnimationActionIndex;   // +0x28
    Tag       m_throwAnimationMessageNameVariable;   // +0x2c
};

#endif
