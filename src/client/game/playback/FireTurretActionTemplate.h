// FireTurretActionTemplate.h -- playback action template for .pst tag "FTAT".
#ifndef SWG_CLIENT_GAME_PLAYBACK_FIRETURRETACTIONTEMPLATE_H
#define SWG_CLIENT_GAME_PLAYBACK_FIRETURRETACTIONTEMPLATE_H

#include "PlaybackActionTemplate.h"
#include "Tag.h"

class Iff;
class PlaybackScript;

class FireTurretActionTemplate : public PlaybackActionTemplate
{
public:
    static void install();
    static void remove();
    static PlaybackActionTemplate *create(Iff &iff);
    static bool isInstalled();

    explicit FireTurretActionTemplate(Iff &iff);
    virtual PlaybackAction *createPlaybackAction() const;
    virtual bool update(float deltaTime, PlaybackScript &script) const;
    virtual ~FireTurretActionTemplate();

    int getAttackerActorIndex() const { return m_attackerActorIndex; }
    int getDefenderActorIndex() const { return m_defenderActorIndex; }
    int getWatcherThreadIndex() const { return m_watcherThreadIndex; }
    int getWatcherActionIndex() const { return m_watcherActionIndex; }
    Tag getIsHitVariable() const { return m_isHitVariable; }

private:
    void load_0000(Iff &iff);

    FireTurretActionTemplate(const FireTurretActionTemplate &);
    FireTurretActionTemplate &operator=(const FireTurretActionTemplate &);

    int       m_attackerActorIndex;   // +0x8
    int       m_defenderActorIndex;   // +0xc
    int       m_watcherThreadIndex;   // +0x10
    int       m_watcherActionIndex;   // +0x14
    Tag       m_isHitVariable;   // +0x18
};

#endif
