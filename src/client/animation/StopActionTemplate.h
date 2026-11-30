// StopActionTemplate.h -- template whose action stops another action in the same script ((thread, action) index pair); .pst tag "STOP".
#ifndef SWG_CLIENT_ANIMATION_STOPACTIONTEMPLATE_H
#define SWG_CLIENT_ANIMATION_STOPACTIONTEMPLATE_H

#include "PlaybackActionTemplate.h"

class Iff;

class StopActionTemplate : public PlaybackActionTemplate
{
public:
    static void install();
    static void remove();
    static PlaybackActionTemplate *create(Iff &iff);

    static void *operator new(size_t size);
    static void operator delete(void *pointer);

    explicit StopActionTemplate(Iff &iff);
    virtual PlaybackAction *createPlaybackAction() const;
    virtual bool update(float deltaTime, PlaybackScript &script) const;
    virtual ~StopActionTemplate();

    int getThreadIndex() const { return m_threadIndex; }
    int getActionIndex() const { return m_actionIndex; }

private:
    void load_0000(Iff &iff);

    int m_threadIndex;   // +8
    int m_actionIndex;   // +0xc
};

#endif
