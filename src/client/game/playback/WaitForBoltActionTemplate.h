// WaitForBoltActionTemplate.h -- playback action template for .pst tag "WFBO".
#ifndef SWG_CLIENT_GAME_PLAYBACK_WAITFORBOLTACTIONTEMPLATE_H
#define SWG_CLIENT_GAME_PLAYBACK_WAITFORBOLTACTIONTEMPLATE_H

#include "PlaybackActionTemplate.h"
#include "Tag.h"

class Iff;

class WaitForBoltActionTemplate : public PlaybackActionTemplate
{
public:
    static void install();
    static void remove();
    static PlaybackActionTemplate *create(Iff &iff);
    static bool isInstalled();

    explicit WaitForBoltActionTemplate(Iff &iff);
    virtual PlaybackAction *createPlaybackAction() const;
    virtual ~WaitForBoltActionTemplate();

    // second constructor: used by FireSetupActionTemplate::update to append a wait action in code
    WaitForBoltActionTemplate(int attackerActorIndex, int defenderActorIndex, bool subtractInitialWait);

    int getAttackerActorIndex() const { return m_attackerActorIndex; }
    int getDefenderActorIndex() const { return m_defenderActorIndex; }
    bool getSubtractInitialWait() const { return m_subtractInitialWait; }

private:
    void load_0002(Iff &iff);

    WaitForBoltActionTemplate(const WaitForBoltActionTemplate &);
    WaitForBoltActionTemplate &operator=(const WaitForBoltActionTemplate &);

    int       m_attackerActorIndex;   // +0x8
    int       m_defenderActorIndex;   // +0xc
    bool      m_subtractInitialWait;   // +0x10
};

#endif
