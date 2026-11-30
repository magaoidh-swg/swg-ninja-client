// ArcTargetActionTemplate.h -- playback action template for .pst tag "ATAT".
#ifndef SWG_CLIENT_GAME_PLAYBACK_ARCTARGETACTIONTEMPLATE_H
#define SWG_CLIENT_GAME_PLAYBACK_ARCTARGETACTIONTEMPLATE_H

#include "PlaybackActionTemplate.h"
#include "Tag.h"

class Iff;

class ArcTargetActionTemplate : public PlaybackActionTemplate
{
public:
    static void install();
    static void remove();
    static PlaybackActionTemplate *create(Iff &iff);
    static bool isInstalled();

    explicit ArcTargetActionTemplate(Iff &iff);
    virtual PlaybackAction *createPlaybackAction() const;
    virtual ~ArcTargetActionTemplate();

    Tag getArcTimeVariable() const { return m_arcTimeVariable; }
    Tag getArcDistanceMultipleVariable() const { return m_distanceMultipleVariable; }
    Tag getArcHeightMultipleVariable() const { return m_heightMultipleVariable; }
    int getAttackerActorIndex() const { return m_attackerActorIndex; }
    int getDefenderActorIndex() const { return m_defenderActorIndex; }

private:
    void load_0000(Iff &iff);
    void load_0001(Iff &iff);

    ArcTargetActionTemplate(const ArcTargetActionTemplate &);
    ArcTargetActionTemplate &operator=(const ArcTargetActionTemplate &);

    Tag       m_arcTimeVariable;   // +0x8
    Tag       m_distanceMultipleVariable;   // +0xc
    Tag       m_heightMultipleVariable;   // +0x10
    int       m_attackerActorIndex;   // +0x14
    int       m_defenderActorIndex;   // +0x18
};

#endif
