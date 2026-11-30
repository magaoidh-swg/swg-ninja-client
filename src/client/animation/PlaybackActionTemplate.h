// PlaybackActionTemplate.h -- immutable, reference counted description of one playback action (loaded from a .pst thread).
#ifndef SWG_CLIENT_ANIMATION_PLAYBACKACTIONTEMPLATE_H
#define SWG_CLIENT_ANIMATION_PLAYBACKACTIONTEMPLATE_H

class PlaybackAction;
class PlaybackScript;

class PlaybackActionTemplate
{
public:
    virtual PlaybackAction *createPlaybackAction() const = 0;                 // slot 0
    virtual bool            update(float deltaTime, PlaybackScript &script) const;
    virtual void            stop(PlaybackScript &script) const;

    void fetch() const { ++m_referenceCount; }                                // PlaybackAction ctor
    void release() const;

    int getReferenceCount() const { return m_referenceCount; }               // test support

protected:
    PlaybackActionTemplate();
    virtual ~PlaybackActionTemplate();

private:
    PlaybackActionTemplate(const PlaybackActionTemplate &);
    PlaybackActionTemplate &operator=(const PlaybackActionTemplate &);

    mutable int m_referenceCount;   // +4
};

#endif
