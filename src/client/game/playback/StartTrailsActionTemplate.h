// StartTrailsActionTemplate.h -- playback action template for .pst tag "TSTR".
#ifndef SWG_CLIENT_GAME_PLAYBACK_STARTTRAILSACTIONTEMPLATE_H
#define SWG_CLIENT_GAME_PLAYBACK_STARTTRAILSACTIONTEMPLATE_H

#include "PlaybackActionTemplate.h"
#include "Tag.h"

class Iff;

class StartTrailsActionTemplate : public PlaybackActionTemplate
{
public:
    static void install();
    static void remove();
    static PlaybackActionTemplate *create(Iff &iff);
    static bool isInstalled();

    explicit StartTrailsActionTemplate(Iff &iff);
    virtual PlaybackAction *createPlaybackAction() const;
    virtual ~StartTrailsActionTemplate();

    int getActorIndex() const { return m_actorIndex; }
    Tag getTrailBitfieldVariable() const { return m_trailBitfieldVariable; }
    Tag getSwooshFilenameVariable() const { return m_swooshFilenameVariable; }

private:
    void load_0000(Iff &iff);
    void load_0001(Iff &iff);

    StartTrailsActionTemplate(const StartTrailsActionTemplate &);
    StartTrailsActionTemplate &operator=(const StartTrailsActionTemplate &);

    int       m_actorIndex;   // +0x8
    Tag       m_trailBitfieldVariable;   // +0xc
    Tag       m_swooshFilenameVariable;   // +0x10
};

#endif
