// AnimationVariantsCommon.h -- helpers shared by the animation template / animation types of this directory (the animation variants).
//
#ifndef SWG_CLIENT_SKELETALANIMATION_ANIMATIONVARIANTSCOMMON_H
#define SWG_CLIENT_SKELETALANIMATION_ANIMATIONVARIANTSCOMMON_H

#include "AnimationEnvironment.h"
#include "SkeletalAnimation.h"
#include "SkeletalAnimationCommon.h"
#include "SkeletalAnimationTemplate.h"
#include <cstdint>
#include <vector>

namespace AnimationVariants
{
    // ordering of the name keyed maps of the original (CrcString::operator<: CRC first, then the string); transparent so lookups can use any CrcString
    struct CrcStringLess
    {
        typedef void is_transparent;
        bool operator()(const CrcString &a, const CrcString &b) const { return a < b; }
    };

    // The caller passes a template reference it already owns (the accessors return templates with the reference count incremented).
    inline SkeletalAnimation *fetchAnimationFromTemplate(const SkeletalAnimationTemplate *animationTemplate, AnimationEnvironment &animationEnvironment, const TransformNameMap &transformNameMap)
    {
        if (!animationTemplate)
            return nullptr;
        SkeletalAnimation *const animation = animationTemplate->fetchSkeletalAnimation(animationEnvironment, transformNameMap);
        animationTemplate->release();
        return animation;
    }

    // fetch + return (the style accessors: `if (t) ++t->refcount; return t;`)
    inline const SkeletalAnimationTemplate *fetchTemplate(const SkeletalAnimationTemplate *animationTemplate)
    {
        if (animationTemplate)
            animationTemplate->fetch();
        return animationTemplate;
    }

    // (style setters) replace a held template: release the old one when it differs, take a reference on the new one
    inline void replaceTemplate(const SkeletalAnimationTemplate *&slot, const SkeletalAnimationTemplate *animationTemplate)
    {
        if (slot == animationTemplate)
            return;
        if (slot)
        {
            slot->release();
            slot = nullptr;
        }
        slot = animationTemplate;
        if (animationTemplate)
            animationTemplate->fetch();
    }

    inline void releaseTemplate(const SkeletalAnimationTemplate *&slot)
    {
        if (slot)
        {
            slot->release();
            slot = nullptr;
        }
    }

    // TreeFile::exists as answered by the installed SkelIff file reader (false when no reader is installed)
    inline bool fileExists(const char *path)
    {
        SkelIff::FileReader reader = SkelIff::getFileReader();
        if (!reader || !path || !path[0])
            return false;
        std::vector<uint8_t> bytes;
        return reader(path, bytes);
    }

    inline void releaseAnimation(SkeletalAnimation *&slot)
    {
        if (slot)
        {
            slot->release();
            slot = nullptr;
        }
    }
}

// Forwards every SkeletalAnimation virtual of `Class` except alterSingleCycle to the SkeletalAnimation reached through `member` (original thunks).
#define SWG_DELEGATE_STARTNEWCYCLE(Class, member)            void Class::startNewCycle() { member->startNewCycle(); }
#define SWG_DELEGATE_TRANSFORMCOUNT(Class, member)           int Class::getTransformCount() const { return member->getTransformCount(); }
#define SWG_DELEGATE_EVALUATE(Class, member)                 void Class::evaluateTransformComponents(int index, Quaternion &rotation, Vector &translation) { member->evaluateTransformComponents(index, rotation, translation); }
#define SWG_DELEGATE_TRANSFORMPRIORITY(Class, member)        int Class::getTransformPriority(int index) const { return member->getTransformPriority(index); }
#define SWG_DELEGATE_LOCOMOTIONPRIORITY(Class, member)       int Class::getLocomotionPriority() const { return member->getLocomotionPriority(); }
#define SWG_DELEGATE_SCALEDLOCOMOTION(Class, member)         void Class::getScaledLocomotion(Quaternion &rotation, Vector &translation) const { member->getScaledLocomotion(rotation, translation); }
#define SWG_DELEGATE_CYCLEDISTANCE(Class, member)            float Class::getCycleScaledLocomotionDistance() const { return member->getCycleScaledLocomotionDistance(); }
#define SWG_DELEGATE_FRAMECOUNT(Class, member)               int Class::getFrameCount() const { return member->getFrameCount(); }
#define SWG_DELEGATE_RECORDEDFPS(Class, member)              float Class::getRecordedFramesPerSecond() const { return member->getRecordedFramesPerSecond(); }
#define SWG_DELEGATE_SETPLAYBACKFPS(Class, member)           void Class::setPlaybackFramesPerSecond(float fps) { member->setPlaybackFramesPerSecond(fps); }
#define SWG_DELEGATE_PLAYBACKFPS(Class, member)              float Class::getPlaybackFramesPerSecond() const { return member->getPlaybackFramesPerSecond(); }
#define SWG_DELEGATE_MESSAGECOUNT(Class, member)             int Class::getMessageCount() const { return member->getMessageCount(); }
#define SWG_DELEGATE_MESSAGENAME(Class, member)              const CrcLowerString &Class::getMessageName(int index) const { return member->getMessageName(index); }
#define SWG_DELEGATE_SIGNALED(Class, member)                 void Class::getSignaledMessages(std::vector<int> &indices, std::vector<float> &elapsed) const { member->getSignaledMessages(indices, elapsed); }
#define SWG_DELEGATE_RESOLVE(Class, member)                  SkeletalAnimation *Class::resolveSkeletalAnimation() { return member->resolveSkeletalAnimation(); }

// the whole group, for classes whose every virtual forwards to `member` (alterSingleCycle excluded)
#define SWG_DELEGATE_ALL(Class, member) \
    SWG_DELEGATE_STARTNEWCYCLE(Class, member) SWG_DELEGATE_TRANSFORMCOUNT(Class, member) SWG_DELEGATE_EVALUATE(Class, member) \
    SWG_DELEGATE_TRANSFORMPRIORITY(Class, member) SWG_DELEGATE_LOCOMOTIONPRIORITY(Class, member) SWG_DELEGATE_SCALEDLOCOMOTION(Class, member) \
    SWG_DELEGATE_CYCLEDISTANCE(Class, member) SWG_DELEGATE_FRAMECOUNT(Class, member) SWG_DELEGATE_RECORDEDFPS(Class, member) \
    SWG_DELEGATE_SETPLAYBACKFPS(Class, member) SWG_DELEGATE_PLAYBACKFPS(Class, member) SWG_DELEGATE_MESSAGECOUNT(Class, member) \
    SWG_DELEGATE_MESSAGENAME(Class, member) SWG_DELEGATE_SIGNALED(Class, member) SWG_DELEGATE_RESOLVE(Class, member)

// Declarations matching SWG_DELEGATE_ALL (inside the class body)
#define SWG_DECLARE_DELEGATES() \
    virtual void  startNewCycle(); \
    virtual int   getTransformCount() const; \
    virtual void  evaluateTransformComponents(int index, Quaternion &rotation, Vector &translation); \
    virtual int   getTransformPriority(int index) const; \
    virtual int   getLocomotionPriority() const; \
    virtual void  getScaledLocomotion(Quaternion &rotation, Vector &translation) const; \
    virtual float getCycleScaledLocomotionDistance() const; \
    virtual int   getFrameCount() const; \
    virtual float getRecordedFramesPerSecond() const; \
    virtual void  setPlaybackFramesPerSecond(float playbackFramesPerSecond); \
    virtual float getPlaybackFramesPerSecond() const; \
    virtual int   getMessageCount() const; \
    virtual const CrcLowerString &getMessageName(int index) const; \
    virtual void  getSignaledMessages(std::vector<int> &signaledMessageIndices, std::vector<float> &elapsedTimeSinceSignal) const; \
    virtual SkeletalAnimation *resolveSkeletalAnimation();

#endif
