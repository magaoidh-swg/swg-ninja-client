// SkeletalAnimationConfig.cpp -- see SkeletalAnimationConfig.h.
#include "SkeletalAnimationConfig.h"

namespace
{
    int  s_animationMaxValidReferenceCount = 0xf;
    int  s_skipActionGenerationFrameCount = 0x1e;
    bool s_logStringSelectorAnimation = false;
    bool s_logActionGeneratorInfo = false;
    SkeletalAppearanceHooks s_hooks;
}

int  SkeletalAnimationConfig::getAnimationMaxValidReferenceCount() { return s_animationMaxValidReferenceCount; }
void SkeletalAnimationConfig::setAnimationMaxValidReferenceCount(int value) { s_animationMaxValidReferenceCount = value; }
int  SkeletalAnimationConfig::getSkipActionGenerationFrameCount() { return s_skipActionGenerationFrameCount; }
void SkeletalAnimationConfig::setSkipActionGenerationFrameCount(int value) { s_skipActionGenerationFrameCount = value; }
bool SkeletalAnimationConfig::getLogStringSelectorAnimation() { return s_logStringSelectorAnimation; }
void SkeletalAnimationConfig::setLogStringSelectorAnimation(bool value) { s_logStringSelectorAnimation = value; }
bool SkeletalAnimationConfig::getLogActionGeneratorInfo() { return s_logActionGeneratorInfo; }
void SkeletalAnimationConfig::setLogActionGeneratorInfo(bool value) { s_logActionGeneratorInfo = value; }

void SkeletalAppearanceHooks::install(const SkeletalAppearanceHooks &hooks) { s_hooks = hooks; }
void SkeletalAppearanceHooks::remove() { s_hooks = SkeletalAppearanceHooks(); }
const SkeletalAppearanceHooks &SkeletalAppearanceHooks::get() { return s_hooks; }
