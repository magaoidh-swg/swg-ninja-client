// HomingTargetActionTemplate.h -- playback action template for .pst tag "HTAT".
#ifndef SWG_CLIENT_GAME_PLAYBACK_HOMINGTARGETACTIONTEMPLATE_H
#define SWG_CLIENT_GAME_PLAYBACK_HOMINGTARGETACTIONTEMPLATE_H

#include "PlaybackActionTemplate.h"
#include "Tag.h"

class Iff;

class HomingTargetActionTemplate : public PlaybackActionTemplate
{
public:
    static void install();
    static void remove();
    static PlaybackActionTemplate *create(Iff &iff);
    static bool isInstalled();

    explicit HomingTargetActionTemplate(Iff &iff);
    virtual PlaybackAction *createPlaybackAction() const;
    virtual ~HomingTargetActionTemplate();

    Tag getTravelTimeVariable() const { return m_travelTimeVariable; }
    Tag getStartDistanceFractionVariable() const { return m_startDistanceFractionVariable; }
    Tag getEndDistanceFractionVariable() const { return m_endDistanceFractionVariable; }
    int getAttackerActorIndex() const { return m_attackerActorIndex; }
    int getDefenderActorIndex() const { return m_defenderActorIndex; }

private:
    void load_0000(Iff &iff);

    HomingTargetActionTemplate(const HomingTargetActionTemplate &);
    HomingTargetActionTemplate &operator=(const HomingTargetActionTemplate &);

    Tag       m_travelTimeVariable;   // +0x8
    Tag       m_startDistanceFractionVariable;   // +0xc
    Tag       m_endDistanceFractionVariable;   // +0x10
    int       m_attackerActorIndex;   // +0x14
    int       m_defenderActorIndex;   // +0x18
};

#endif
