// TimeScaleSkeletalAnimationTemplate.h -- TSCL: wraps one child animation template and plays it at a constant multiple of the elapsed time.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_TIMESCALESKELETALANIMATIONTEMPLATE_H
#define SWG_CLIENT_SKELETALANIMATION_TIMESCALESKELETALANIMATIONTEMPLATE_H

#include "SkeletalAnimationTemplate.h"

class TimeScaleSkeletalAnimationTemplate : public SkeletalAnimationTemplate
{
public:
    static void install();
    static void remove();
    static bool isInstalled();
    static SkeletalAnimationTemplate *create(const CrcLowerString &name, Iff &iff);
    static void setUiFactory(SkeletalAnimationTemplateUiFactory *uiFactory);        // only stores the pointer; remove deletes the last factory

    TimeScaleSkeletalAnimationTemplate(const CrcString &name, Iff &iff);
    TimeScaleSkeletalAnimationTemplate();                                           // not in the original (tools / tests): multiplier 1, no child

    virtual SkeletalAnimation *fetchSkeletalAnimation(AnimationEnvironment &animationEnvironment, const TransformNameMap &transformNameMap) const;
    virtual bool supportsWriting() const;
    virtual void write(IffWriter &iff) const;
    virtual const SkeletalAnimationTemplateUiFactory *getConstUiFactory() const;
    virtual void garbageCollect() const;

    void  setFrameRateMultiplier(float frameRateMultiplier);                        // ignored unless > 0 or NaN, like the original
    float getFrameRateMultiplier() const { return m_frameRateMultiplier; }
    float getInverseFrameRateMultiplier() const { return m_inverseFrameRateMultiplier; }
    void  setChildTemplate(const SkeletalAnimationTemplate *childTemplate);
    const SkeletalAnimationTemplate *getChildTemplate() const { return m_childTemplate; }

protected:
    virtual ~TimeScaleSkeletalAnimationTemplate();

private:
    void load_0000(Iff &iff);

    float m_frameRateMultiplier;                      // +0x18
    float m_inverseFrameRateMultiplier;               // +0x1c
    const SkeletalAnimationTemplate *m_childTemplate; // +0x20
};

#endif
