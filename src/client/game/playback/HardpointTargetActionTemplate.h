// HardpointTargetActionTemplate.h -- playback action template for .pst tag "HPTA".
#ifndef SWG_CLIENT_GAME_PLAYBACK_HARDPOINTTARGETACTIONTEMPLATE_H
#define SWG_CLIENT_GAME_PLAYBACK_HARDPOINTTARGETACTIONTEMPLATE_H

#include "PlaybackActionTemplate.h"
#include "Tag.h"

#include <cstddef>

class Iff;

class HardpointTargetActionTemplate : public PlaybackActionTemplate
{
public:
    static void install();
    static void remove();
    static PlaybackActionTemplate *create(Iff &iff);
    static bool isInstalled();

    static void *operator new(size_t size);
    static void  operator delete(void *pointer);

    explicit HardpointTargetActionTemplate(Iff &iff);
    virtual PlaybackAction *createPlaybackAction() const;
    virtual ~HardpointTargetActionTemplate();

    int getAttackerActorIndex() const { return m_attackerActorIndex; }
    int getDefenderActorIndex() const { return m_defenderActorIndex; }
    Tag getHardpointNameVariable() const { return m_hardpointNameVariable; }

private:
    void load_0000(Iff &iff);

    HardpointTargetActionTemplate(const HardpointTargetActionTemplate &);
    HardpointTargetActionTemplate &operator=(const HardpointTargetActionTemplate &);

    int       m_attackerActorIndex;   // +0x8
    int       m_defenderActorIndex;   // +0xc
    Tag       m_hardpointNameVariable;   // +0x10
};

#endif
