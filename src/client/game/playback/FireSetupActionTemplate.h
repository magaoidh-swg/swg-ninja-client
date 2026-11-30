// FireSetupActionTemplate.h -- playback action template for .pst tag "FISU".
#ifndef SWG_CLIENT_GAME_PLAYBACK_FIRESETUPACTIONTEMPLATE_H
#define SWG_CLIENT_GAME_PLAYBACK_FIRESETUPACTIONTEMPLATE_H

#include "PlaybackActionTemplate.h"
#include "Tag.h"

class Iff;
class PlaybackScript;

class FireSetupActionTemplate : public PlaybackActionTemplate
{
public:
    static void install();
    static void remove();
    static PlaybackActionTemplate *create(Iff &iff);
    static bool isInstalled();

    explicit FireSetupActionTemplate(Iff &iff);
    virtual PlaybackAction *createPlaybackAction() const;
    virtual bool update(float deltaTime, PlaybackScript &script) const;
    virtual ~FireSetupActionTemplate();

    int getAttackerActorIndex() const { return m_attackerActorIndex; }
    int getDefenderActorIndex() const { return m_defenderActorIndex; }
    int getTargetMode() const { return m_targetMode; }                     // 0x10 (read by the update helpers)
    int getAnimationThreadIndex() const { return m_animationThreadIndex; }   // +0x14
    int getAnimationActionIndex() const { return m_animationActionIndex; }   // +0x18

private:
    void load_0002(Iff &iff);

    FireSetupActionTemplate(const FireSetupActionTemplate &);
    FireSetupActionTemplate &operator=(const FireSetupActionTemplate &);

    int       m_attackerActorIndex;   // +0x8
    int       m_defenderActorIndex;   // +0xc
    int       m_targetMode;   // +0x10
    int       m_animationThreadIndex;   // +0x14
    int       m_animationActionIndex;   // +0x18
};

#endif
