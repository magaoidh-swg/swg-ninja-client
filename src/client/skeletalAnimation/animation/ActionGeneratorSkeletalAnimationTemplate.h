// ActionGeneratorSkeletalAnimationTemplate.h -- AGAT: an idle (looping) animation that now and then fires a random action by name.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_ACTIONGENERATORSKELETALANIMATIONTEMPLATE_H
#define SWG_CLIENT_SKELETALANIMATION_ACTIONGENERATORSKELETALANIMATIONTEMPLATE_H

#include "SkeletalAnimationTemplate.h"
#include <vector>

class ActionGeneratorSkeletalAnimationTemplate : public SkeletalAnimationTemplate
{
public:
    class ActionData
    {
    public:
        ActionData(const CrcString &actionName, float relativeWeight) : m_actionName(actionName), m_relativeWeight(relativeWeight), m_maxPercentileRoll(0.0f) {}
        const CrcLowerString &getActionName() const { return m_actionName; }
        float getRelativeWeight() const { return m_relativeWeight; }
        float getMaxPercentileRoll() const { return m_maxPercentileRoll; }
    private:
        friend class ActionGeneratorSkeletalAnimationTemplate;
        CrcLowerString m_actionName;        // +0
        float          m_relativeWeight;    // +0x10
        float          m_maxPercentileRoll; // +0x14
    };

    static void install();
    static void remove();
    static bool isInstalled();
    static SkeletalAnimationTemplate *create(const CrcLowerString &name, Iff &iff);
    static void setUiFactory(SkeletalAnimationTemplateUiFactory *uiFactory);        // deletes the previous one; the factory is owned from now on

    ActionGeneratorSkeletalAnimationTemplate(const CrcString &name, Iff &iff);
    ActionGeneratorSkeletalAnimationTemplate();

    virtual SkeletalAnimation *fetchSkeletalAnimation(AnimationEnvironment &animationEnvironment, const TransformNameMap &transformNameMap) const;
    virtual bool supportsWriting() const;
    virtual void write(IffWriter &iff) const;
    virtual const SkeletalAnimationTemplateUiFactory *getConstUiFactory() const;
    virtual void garbageCollect() const;

    float                 getElapsedTimeUntilNextAction() const;
    const CrcLowerString &randomSelectActionName() const;
    const SkeletalAnimationTemplate *fetchLoopingAnimationTemplate() const;
    void                  setLoopingSkeletalAnimationTemplate(const SkeletalAnimationTemplate *loopingTemplate);
    int                   getActionCount() const { return static_cast<int>(m_actionDataVector.size()); }
    const CrcLowerString &getActionName(int index) const;
    void                  addNewAction(const CrcString &actionName, float relativeWeight);
    void                  removeAction(const CrcString &actionName);
    float                 getRelativeWeight(const CrcString &actionName) const;
    void                  setRelativeWeight(const CrcString &actionName, float relativeWeight);
    void                  changeActionName(const CrcString &oldActionName, const CrcString &newActionName);
    void                  setActionElapsedTimesForTesting(float minimum, float maximum) { m_minActionElapsedTime = minimum; m_maxActionElapsedTime = maximum; }   // test helper (the original sets these while loading INFO)
    float                 getMinActionElapsedTime() const { return m_minActionElapsedTime; }
    float                 getMaxActionElapsedTime() const { return m_maxActionElapsedTime; }
    const ActionData     *getActionData(int index) const { return m_actionDataVector[static_cast<size_t>(index)]; }

    static bool shouldLogInfo();

protected:
    virtual ~ActionGeneratorSkeletalAnimationTemplate();

private:
    void load_0000(Iff &iff);
    void computePercentileData();
    ActionData *findActionData(const CrcString &actionName) const;

    float                      m_minActionElapsedTime;        // +0x18
    float                      m_maxActionElapsedTime;        // +0x1c
    std::vector<ActionData *>  m_actionDataVector;            // +0x20 (heap vector pointer in the original)
    const SkeletalAnimationTemplate *m_loopingAnimationTemplate;   // +0x24
};

#endif
