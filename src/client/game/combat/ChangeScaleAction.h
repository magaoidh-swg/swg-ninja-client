// ChangeScaleAction.h -- the runtime action of the "SCAL" playback action template: blends the scale of a creature actor linearly between its current scale factor
// and a target scale over a duration (Object::setScale with the same value on all three axes).
//
#ifndef SWG_CLIENT_GAME_COMBAT_CHANGESCALEACTION_H
#define SWG_CLIENT_GAME_COMBAT_CHANGESCALEACTION_H

#include "PlaybackAction.h"

class ChangeScaleActionTemplate;

class ChangeScaleAction : public PlaybackAction
{
public:
    explicit ChangeScaleAction(const ChangeScaleActionTemplate &actionTemplate);
    virtual ~ChangeScaleAction();

    virtual bool update(float deltaTime, PlaybackScript &script);

    // test support
    bool  isInitialized() const { return m_initialized; }
    float getScaleRate() const { return m_scaleRate; }
    float getElapsedTime() const { return m_elapsedTime; }
    float getDuration() const { return m_duration; }
    float getBaseScale() const { return m_baseScale; }

private:
    ChangeScaleAction(const ChangeScaleAction &);
    ChangeScaleAction &operator=(const ChangeScaleAction &);

    const ChangeScaleActionTemplate &getOurTemplate() const;
    bool initialize(PlaybackScript &script);

    bool  m_initialized;   // +8
    float m_scaleRate;     // +0xc
    float m_elapsedTime;   // +0x10
    float m_duration;      // +0x14
    float m_baseScale;     // +0x18
};

#endif
