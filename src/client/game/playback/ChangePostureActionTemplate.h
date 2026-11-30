// ChangePostureActionTemplate.h -- playback action template for .pst tag "CPSA".
#ifndef SWG_CLIENT_GAME_PLAYBACK_CHANGEPOSTUREACTIONTEMPLATE_H
#define SWG_CLIENT_GAME_PLAYBACK_CHANGEPOSTUREACTIONTEMPLATE_H

#include "PlaybackActionTemplate.h"
#include "Tag.h"

class Iff;
class PlaybackScript;

class ChangePostureActionTemplate : public PlaybackActionTemplate
{
public:
    static void install();
    static void remove();
    static PlaybackActionTemplate *create(Iff &iff);
    static bool isInstalled();

    explicit ChangePostureActionTemplate(Iff &iff);
    virtual PlaybackAction *createPlaybackAction() const;
    virtual bool update(float deltaTime, PlaybackScript &script) const;
    virtual ~ChangePostureActionTemplate();

    int getActorIndex() const { return m_actorIndex; }
    int getDestinationPosture(const PlaybackScript &script) const;   // int script variable, 0 when it is missing

private:
    void load_0000(Iff &iff);

    ChangePostureActionTemplate(const ChangePostureActionTemplate &);
    ChangePostureActionTemplate &operator=(const ChangePostureActionTemplate &);

    int       m_actorIndex;   // +0x8
    Tag       m_destinationPostureVariable;   // +0xc
};

#endif
