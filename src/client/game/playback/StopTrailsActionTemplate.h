// StopTrailsActionTemplate.h -- playback action template for .pst tag "TSTP".
#ifndef SWG_CLIENT_GAME_PLAYBACK_STOPTRAILSACTIONTEMPLATE_H
#define SWG_CLIENT_GAME_PLAYBACK_STOPTRAILSACTIONTEMPLATE_H

#include "PlaybackActionTemplate.h"
#include "Tag.h"

class Iff;
class PlaybackScript;

class StopTrailsActionTemplate : public PlaybackActionTemplate
{
public:
    static void install();
    static void remove();
    static PlaybackActionTemplate *create(Iff &iff);
    static bool isInstalled();

    explicit StopTrailsActionTemplate(Iff &iff);
    virtual PlaybackAction *createPlaybackAction() const;
    virtual bool update(float deltaTime, PlaybackScript &script) const;
    virtual ~StopTrailsActionTemplate();

    int getStartTrailsThreadIndex() const { return m_startTrailsThreadIndex; }
    int getStartTrailsActionIndex() const { return m_startTrailsActionIndex; }

private:
    void load_0000(Iff &iff);

    StopTrailsActionTemplate(const StopTrailsActionTemplate &);
    StopTrailsActionTemplate &operator=(const StopTrailsActionTemplate &);

    int       m_startTrailsThreadIndex;   // +0x8
    int       m_startTrailsActionIndex;   // +0xc
};

#endif
