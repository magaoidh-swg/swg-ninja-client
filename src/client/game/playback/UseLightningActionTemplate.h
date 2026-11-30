// UseLightningActionTemplate.h -- playback action template for .pst tag "ULAT".
#ifndef SWG_CLIENT_GAME_PLAYBACK_USELIGHTNINGACTIONTEMPLATE_H
#define SWG_CLIENT_GAME_PLAYBACK_USELIGHTNINGACTIONTEMPLATE_H

#include "PlaybackActionTemplate.h"
#include "Tag.h"

#include <cstddef>

class Iff;

class UseLightningActionTemplate : public PlaybackActionTemplate
{
public:
    static void install();
    static void remove();
    static PlaybackActionTemplate *create(Iff &iff);
    static bool isInstalled();

    static void *operator new(size_t size);
    static void  operator delete(void *pointer);

    explicit UseLightningActionTemplate(Iff &iff);
    virtual PlaybackAction *createPlaybackAction() const;
    virtual ~UseLightningActionTemplate();

    int getAttackerActorIndex() const { return m_attackerActorIndex; }
    int getDefenderActorIndex() const { return m_defenderActorIndex; }
    Tag getAppearanceTemplateVariableTag() const { return m_appearanceTemplateVariableTag; }
    Tag getLevelVariableTag() const { return m_levelVariableTag; }
    Tag getTotalTimeVariableTag() const { return m_totalTimeVariableTag; }
    Tag getGrowTimeFractionVariableTag() const { return m_growTimeFractionVariableTag; }
    Tag getDeathTimeFractionVariableTag() const { return m_deathTimeFractionVariableTag; }
    Tag getBeginSoundVariableTag() const { return m_beginSoundVariableTag; }
    Tag getLoopSoundVariableTag() const { return m_loopSoundVariableTag; }
    Tag getEndSoundVariableTag() const { return m_endSoundVariableTag; }
    Tag getBeamRotationRadiusVariableTag() const { return m_beamRotationRadiusVariableTag; }
    Tag getBeamDpsRotationRateVariableTag() const { return m_beamRotationRateVariableTag; }
    Tag getHardpointVariableTag(int index) const { return index == 0 ? m_hardpointVariableTag0 : m_hardpointVariableTag1; }   // the original indexes the two tags as an array, without a range check

private:
    void load_0000(Iff &iff);
    void load_0001(Iff &iff);
    void load_0002(Iff &iff);

    UseLightningActionTemplate(const UseLightningActionTemplate &);
    UseLightningActionTemplate &operator=(const UseLightningActionTemplate &);

    int       m_attackerActorIndex;   // +0x8
    int       m_defenderActorIndex;   // +0xc
    Tag       m_appearanceTemplateVariableTag;   // +0x10
    Tag       m_hardpointVariableTag0;   // +0x14
    Tag       m_hardpointVariableTag1;   // +0x18
    Tag       m_levelVariableTag;   // +0x1c
    Tag       m_totalTimeVariableTag;   // +0x20
    Tag       m_growTimeFractionVariableTag;   // +0x24
    Tag       m_deathTimeFractionVariableTag;   // +0x28
    Tag       m_beginSoundVariableTag;   // +0x2c
    Tag       m_loopSoundVariableTag;   // +0x30
    Tag       m_endSoundVariableTag;   // +0x34
    Tag       m_beamRotationRadiusVariableTag;   // +0x38
    Tag       m_beamRotationRateVariableTag;   // +0x3c
};

#endif
