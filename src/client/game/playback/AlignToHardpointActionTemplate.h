// AlignToHardpointActionTemplate.h -- playback action template for .pst tag "ALHP".
#ifndef SWG_CLIENT_GAME_PLAYBACK_ALIGNTOHARDPOINTACTIONTEMPLATE_H
#define SWG_CLIENT_GAME_PLAYBACK_ALIGNTOHARDPOINTACTIONTEMPLATE_H

#include "PlaybackActionTemplate.h"
#include "Tag.h"

class Iff;

class AlignToHardpointActionTemplate : public PlaybackActionTemplate
{
public:
    static void install();
    static void remove();
    static PlaybackActionTemplate *create(Iff &iff);
    static bool isInstalled();

    explicit AlignToHardpointActionTemplate(Iff &iff);
    virtual PlaybackAction *createPlaybackAction() const;
    virtual ~AlignToHardpointActionTemplate();

    int getMoveActorIndex() const { return m_moveActorIndex; }
    int getAlignmentActorIndex() const { return m_alignmentActorIndex; }
    Tag getAlignmentHardpointNameVariable() const { return m_alignmentHardpointNameVariable; }

private:
    void load_0000(Iff &iff);

    AlignToHardpointActionTemplate(const AlignToHardpointActionTemplate &);
    AlignToHardpointActionTemplate &operator=(const AlignToHardpointActionTemplate &);

    int       m_moveActorIndex;   // +0x8
    int       m_alignmentActorIndex;   // +0xc
    Tag       m_alignmentHardpointNameVariable;   // +0x10
};

#endif
