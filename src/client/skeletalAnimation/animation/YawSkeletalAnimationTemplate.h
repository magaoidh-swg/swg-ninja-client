// YawSkeletalAnimationTemplate.h -- YWAT: selects one of three child animation templates (left / right / none) from the "yaw_dir" environment value.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_YAWSKELETALANIMATIONTEMPLATE_H
#define SWG_CLIENT_SKELETALANIMATION_YAWSKELETALANIMATIONTEMPLATE_H

#include "SkeletalAnimationTemplate.h"

class YawSkeletalAnimationTemplate : public SkeletalAnimationTemplate
{
public:
    static void install();
    static void remove();                                                           // install adds it to the ExitChain
    static bool isInstalled();
    static SkeletalAnimationTemplate *create(const CrcLowerString &name, Iff &iff);
    static void setUiFactory(SkeletalAnimationTemplateUiFactory *uiFactory);        // deletes the previous factory and takes ownership of the new one

    YawSkeletalAnimationTemplate(const CrcString &name, Iff &iff);
    YawSkeletalAnimationTemplate();                                                 // empty template for tools / tests (members null)

    virtual SkeletalAnimation *fetchSkeletalAnimation(AnimationEnvironment &animationEnvironment, const TransformNameMap &transformNameMap) const;
    virtual bool supportsWriting() const;
    virtual void write(IffWriter &iff) const;
    virtual const SkeletalAnimationTemplateUiFactory *getConstUiFactory() const;
    virtual void garbageCollect() const;

    const SkeletalAnimationTemplate *fetchYawLeftAnimationTemplate() const;
    const SkeletalAnimationTemplate *fetchYawRightAnimationTemplate() const;
    const SkeletalAnimationTemplate *fetchNoYawAnimationTemplate() const;
    void setYawLeftAnimationTemplate(const SkeletalAnimationTemplate *animationTemplate);
    void setYawRightAnimationTemplate(const SkeletalAnimationTemplate *animationTemplate);
    void setNoYawAnimationTemplate(const SkeletalAnimationTemplate *animationTemplate);

protected:
    virtual ~YawSkeletalAnimationTemplate();

private:
    void load_0000(Iff &iff);

    const SkeletalAnimationTemplate *m_yawLeftAnimationTemplate;     // +0x18
    const SkeletalAnimationTemplate *m_yawRightAnimationTemplate;    // +0x1c
    const SkeletalAnimationTemplate *m_noYawAnimationTemplate;       // +0x20
};

#endif
