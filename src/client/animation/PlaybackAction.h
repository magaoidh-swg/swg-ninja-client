// PlaybackAction.h -- one running action in a PlaybackScript thread (instance state; its immutable data lives in the PlaybackActionTemplate).
#ifndef SWG_CLIENT_ANIMATION_PLAYBACKACTION_H
#define SWG_CLIENT_ANIMATION_PLAYBACKACTION_H

class PlaybackActionTemplate;
class PlaybackScript;

class PlaybackAction
{
public:
    virtual ~PlaybackAction();

    virtual void  notifyActorAdded(PlaybackScript &playbackScript, int actorIndex);
    virtual void  notifyRemovingActor(PlaybackScript &playbackScript, int actorIndex);
    virtual void  cleanup(PlaybackScript &playbackScript);

    virtual bool  update(float deltaTime, PlaybackScript &script) = 0;          // slot 4: true = still running (stalls the thread)
    virtual void  stop(PlaybackScript &script);
    virtual float getMaxReasonableUpdateTime() const;

    const PlaybackActionTemplate *getPlaybackActionTemplate() const { return m_playbackActionTemplate; }

protected:
    explicit PlaybackAction(const PlaybackActionTemplate *playbackActionTemplate);

private:
    PlaybackAction();
    PlaybackAction(const PlaybackAction &);
    PlaybackAction &operator=(const PlaybackAction &);

    const PlaybackActionTemplate *m_playbackActionTemplate;   // +4
};

#endif
