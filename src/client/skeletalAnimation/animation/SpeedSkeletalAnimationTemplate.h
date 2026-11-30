// SpeedSkeletalAnimationTemplate.h -- SPAT: a set of locomotion animation templates of different recorded speeds (plus an idle one).
//
#ifndef SWG_CLIENT_SKELETALANIMATION_SPEEDSKELETALANIMATIONTEMPLATE_H
#define SWG_CLIENT_SKELETALANIMATION_SPEEDSKELETALANIMATIONTEMPLATE_H

#include "AnimationVariantsCommon.h"
#include <vector>

class SpeedSkeletalAnimationTemplate : public SkeletalAnimationTemplate
{
public:
    static void install();
    static void remove();
    static bool isInstalled();
    static SkeletalAnimationTemplate *create(const CrcLowerString &name, Iff &iff);
    static void setUiFactory(SkeletalAnimationTemplateUiFactory *uiFactory);        // deletes the previous factory and takes ownership of the new one

    SpeedSkeletalAnimationTemplate(const CrcString &name, Iff &iff);
    SpeedSkeletalAnimationTemplate();

    virtual SkeletalAnimation *fetchSkeletalAnimation(AnimationEnvironment &animationEnvironment, const TransformNameMap &transformNameMap) const;
    virtual bool supportsWriting() const;
    virtual void write(IffWriter &iff) const;
    virtual const SkeletalAnimationTemplateUiFactory *getConstUiFactory() const;
    virtual void garbageCollect() const;

    int  getSpeedChoiceCount() const;
    const SkeletalAnimationTemplate *fetchSpeedChoiceAnimationTemplate(int index) const;
    void addSpeedChoiceAnimationTemplate(const SkeletalAnimationTemplate *speedChoiceTemplate);
    void removeSpeedChoiceAnimationTemplate(const SkeletalAnimationTemplate *speedChoiceTemplate);

protected:
    virtual ~SpeedSkeletalAnimationTemplate();

private:
    void load_0000(Iff &iff);
    int  countWritableSpeedChoices() const;

    std::vector<const SkeletalAnimationTemplate *> m_speedChoiceTemplates;          // +0x18
};

#endif
