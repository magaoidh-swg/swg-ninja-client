// PriorityBlendAnimationTemplate.h -- PBAT: two component animation templates blended by priority, plus the index of the primary one.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_PRIORITYBLENDANIMATIONTEMPLATE_H
#define SWG_CLIENT_SKELETALANIMATION_PRIORITYBLENDANIMATIONTEMPLATE_H

#include "AnimationVariantsCommon.h"

class PriorityBlendAnimationTemplate : public SkeletalAnimationTemplate
{
public:
    enum { MAX_COMPONENT_COUNT = 2 };

    static void install();
    static void remove();
    static bool isInstalled();
    static SkeletalAnimationTemplate *create(const CrcLowerString &name, Iff &iff);
    static void setUiFactory(SkeletalAnimationTemplateUiFactory *uiFactory);        // deletes the previous one; the factory is owned from now on

    PriorityBlendAnimationTemplate(const CrcString &name, Iff &iff);
    PriorityBlendAnimationTemplate();                                               // (tools / tests) primary index -1, no components

    virtual SkeletalAnimation *fetchSkeletalAnimation(AnimationEnvironment &animationEnvironment, const TransformNameMap &transformNameMap) const;
    virtual bool supportsWriting() const;
    virtual void write(IffWriter &iff) const;
    virtual const SkeletalAnimationTemplateUiFactory *getConstUiFactory() const;

    int  getPrimaryAnimationIndex() const { return m_primaryAnimationIndex; }
    void setPrimaryAnimationIndex(int index) { m_primaryAnimationIndex = index; }
    const SkeletalAnimationTemplate *fetchComponentAnimationTemplate(int index) const;
    void setComponentAnimationTemplate(int index, const SkeletalAnimationTemplate *animationTemplate);

protected:
    virtual ~PriorityBlendAnimationTemplate();

private:
    void load_0000(Iff &iff);

    int                              m_primaryAnimationIndex;                       // +0x18
    const SkeletalAnimationTemplate *m_componentTemplates[MAX_COMPONENT_COUNT];     // +0x1c
};

#endif
