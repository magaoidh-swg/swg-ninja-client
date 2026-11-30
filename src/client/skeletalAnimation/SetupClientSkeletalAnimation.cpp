// SetupClientSkeletalAnimation.cpp -- see SetupClientSkeletalAnimation.h.
#include "SetupClientSkeletalAnimation.h"
#include "SkeletalAnimationTemplate.h"
#include "SkeletonTemplate.h"
#include "KeyframeSkeletalAnimationTemplate.h"
#include "CompressedKeyframeAnimationTemplate.h"
#include "AnimationPriorityMap.h"
#include "ActionGeneratorSkeletalAnimationTemplate.h"
#include "DirectionSkeletalAnimationTemplate.h"
#include "PriorityBlendAnimationTemplate.h"
#include "ProxySkeletalAnimationTemplate.h"
#include "SkeletalAnimationConfig.h"
#include "SpeedSkeletalAnimationTemplate.h"
#include "StringSelectorSkeletalAnimationTemplate.h"
#include "TimeScaleSkeletalAnimationTemplate.h"
#include "TransformMask.h"
#include "YawSkeletalAnimationTemplate.h"

namespace
{
    bool s_installed = false;
}

void SetupClientSkeletalAnimation::install(const Data &data)
{
    if (s_installed)
        throw SkeletalAnimationError("SetupClientSkeletalAnimation already installed");
    if (data.installAnimationVariants)
        AnimationPriorityMap::install("animation/priority_map.iff");                // before the template lists, like the original
    SkeletonTemplateList::install();
    BasicSkeletonTemplate::install();
    LodSkeletonTemplate::install(data.allowLod0Skipping, data.config);
    if (data.installAnimationVariants)
        TransformMaskList::install();
    SkeletalAnimationTemplateList::install();
    SkeletalAnimationTemplate::install();
    if (data.installAnimationVariants)
        SkeletalAnimation::install(SkeletalAnimationConfig::getAnimationMaxValidReferenceCount());
    CompressedKeyframeAnimationTemplate::install();
    KeyframeSkeletalAnimationTemplate::install();
    if (data.installAnimationVariants)
    {
        ProxySkeletalAnimationTemplate::install();
        DirectionSkeletalAnimationTemplate::install();
        PriorityBlendAnimationTemplate::install();
        SpeedSkeletalAnimationTemplate::install();
        StringSelectorSkeletalAnimationTemplate::install();
        TimeScaleSkeletalAnimationTemplate::install();
        ActionGeneratorSkeletalAnimationTemplate::install();
        YawSkeletalAnimationTemplate::install();
    }
    s_installed = true;
}

void SetupClientSkeletalAnimation::remove()
{
    if (!s_installed)
        return;
    if (YawSkeletalAnimationTemplate::isInstalled())
    {
        YawSkeletalAnimationTemplate::remove();
        ActionGeneratorSkeletalAnimationTemplate::remove();
        TimeScaleSkeletalAnimationTemplate::remove();
        StringSelectorSkeletalAnimationTemplate::remove();
        SpeedSkeletalAnimationTemplate::remove();
        PriorityBlendAnimationTemplate::remove();
        DirectionSkeletalAnimationTemplate::remove();
        ProxySkeletalAnimationTemplate::remove();
        SkeletalAnimation::remove();
        TransformMaskList::remove();
        AnimationPriorityMap::remove();
    }
    KeyframeSkeletalAnimationTemplate::remove();
    CompressedKeyframeAnimationTemplate::remove();
    LodSkeletonTemplate::remove();
    BasicSkeletonTemplate::remove();
    SkeletonTemplateList::remove();
    SkeletalAnimationTemplateList::remove();
    s_installed = false;
}

bool SetupClientSkeletalAnimation::isInstalled() { return s_installed; }
