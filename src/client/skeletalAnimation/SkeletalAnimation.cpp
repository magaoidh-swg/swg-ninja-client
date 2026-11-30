// SkeletalAnimation.cpp -- see SkeletalAnimation.h.
#include "SkeletalAnimation.h"
#include "SkeletalAnimationTemplate.h"
#include "Fatal.h"

SkeletalAnimation::SkeletalAnimation(const SkeletalAnimationTemplate *skeletalAnimationTemplate)
    : m_referenceCount(0), m_skeletalAnimationTemplate(skeletalAnimationTemplate), m_notification(nullptr)
{
    if (skeletalAnimationTemplate)
        skeletalAnimationTemplate->fetch();
}

SkeletalAnimation::~SkeletalAnimation()
{
    if (m_referenceCount != 0)
        Fatal("Expecting zero outstanding references");
    if (m_skeletalAnimationTemplate)
    {
        m_skeletalAnimationTemplate->release();
        m_skeletalAnimationTemplate = nullptr;
    }
}

namespace
{
    int s_maxValidReferenceCount = 15;      // the animationMaxValidReferenceCount default
    bool s_installed = false;

    void checkReferenceCount(int referenceCount)
    {
        if (referenceCount < 1 || s_maxValidReferenceCount < referenceCount)
            Fatal("SkeletalAnimation has invalid reference count [%d], valid range is [0 .. %d].", referenceCount, s_maxValidReferenceCount);
    }
}

// ExitChain "SkeletalAnimation" -> clears the flag
void SkeletalAnimation::install(int maxValidReferenceCount)
{
    s_maxValidReferenceCount = maxValidReferenceCount;
    if (s_maxValidReferenceCount < 1)
        Fatal("s_maxValidReferenceCount should be >= 1, specified value is [%d].", s_maxValidReferenceCount);
    s_installed = true;
}

void SkeletalAnimation::remove() { s_installed = false; }
int  SkeletalAnimation::getMaxValidReferenceCount() { return s_maxValidReferenceCount; }

void SkeletalAnimation::release() const
{
    checkReferenceCount(m_referenceCount);
    --m_referenceCount;
    if (m_referenceCount == 0)
        delete this;
}

void SkeletalAnimation::getTransformPriorityRange(int &minimum, int &maximum) const
{
    checkReferenceCount(m_referenceCount);
    const int count = getTransformCount();
    if (count < 1)
    {
        minimum = -1;
        maximum = -1;
        return;
    }
    minimum = 0x7fffffff;
    maximum = static_cast<int>(0x80000000u);
    for (int i = 0; i < count; ++i)
    {
        const int priority = getTransformPriority(i);
        if (priority < minimum)
            minimum = priority;
        if (maximum < priority)
            maximum = priority;
    }
}

const CrcString &SkeletalAnimation::getTemplateName() const
{
    checkReferenceCount(m_referenceCount);
    const SkeletalAnimation *animation = this;
    for (;;)
    {
        if (animation->m_skeletalAnimationTemplate)
        {
            const CrcString &name = animation->m_skeletalAnimationTemplate->getName();
            const char *s = name.getString();
            if (s && s[0])
                return name;
        }
        SkeletalAnimation *resolved = const_cast<SkeletalAnimation *>(animation)->resolveSkeletalAnimation();
        if (resolved == animation || !resolved)
            return CrcLowerString::getEmpty();
        animation = resolved;
    }
}

int SkeletalAnimation::compareLocomotionPriority(const SkeletalAnimation &a, const SkeletalAnimation &b)
{
    const int pa = a.getLocomotionPriority();
    const int pb = b.getLocomotionPriority();
    if (pb < pa)
        return -1;
    return pa < pb ? 1 : 0;
}

int SkeletalAnimation::compareTransformPriorityRange(const SkeletalAnimation &a, const SkeletalAnimation &b)
{
    int minA, maxA, minB, maxB;
    a.getTransformPriorityRange(minA, maxA);
    b.getTransformPriorityRange(minB, maxB);
    if (maxB < minA)
        return -1;
    return maxA < minB ? 1 : 0;
}

int SkeletalAnimation::comparePriority(const SkeletalAnimation &a, const SkeletalAnimation &b)
{
    const int first = compareTransformPriorityRange(a, b);
    const int second = compareLocomotionPriority(a, b);
    return first == second ? first : 0;
}
