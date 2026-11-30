// ConfigClientSkeletalAnimation.cpp -- see ConfigClientSkeletalAnimation.h.
#include "ConfigClientSkeletalAnimation.h"
#include "ConfigFile.h"
#include "DebugFlags.h"
#include "SkeletalAnimationConfig.h"

namespace
{
    const char *const kSection = "ClientSkeletalAnimation";

    int   s_freeShaderPrimitiveFrameCount = 0x1c2;
    float s_noRenderScreenFraction = 0.01f;
    float s_noSkinningScreenFraction = 0.005f;
    float s_batchRenderScreenFraction = 0.0625f;
    float s_hardSkinningScreenFraction = 0.25f;
    float s_lod3ScreenFraction = 0.05f;
    float s_lod2ScreenFraction = 0.1f;
    float s_lod1ScreenFraction = 0.2f;
    float s_targetPitchClampDegrees = 45.0f;
    float s_lookAtYawClampDegrees = 70.0f;
    float s_maxHeadTurnSpeed = 600.0f;
    int   s_missingLodWarningThreshold = 4;
    bool  s_logStateTraversal = false;
    bool  s_logActionSelection = false;
    bool  s_logAnimationLoading = false;
    bool  s_logAnimationLookup = false;
    bool  s_logSktCreateDestroy = false;
    bool  s_logStringSelectorAnimation = false;
    bool  s_renderPlaybackScriptFeedback = false;
    bool  s_allowSameTrackTrumping = true;
    bool  s_logSameTrackTrumping = false;
    bool  s_lodManagerEnable = true;
    float s_lodManagerFirstLodCount = 2.5f;
    int   s_lodManagerEveryOtherFrameSkinningCharacterCount = 10;
    int   s_lodManagerHardSkinningCharacterCount = 5;
    int   s_skipActionGenerationFrameCount = 0x1e;
    int   s_animationMaxValidReferenceCount = 0xf;
    int   s_controllerMaxChannelCount = 0xf;
    bool  s_skeletonSegmentSanityCheckerEnabled = false;
    bool  s_optimizeSkinnedIndexBuffers = false;

    int  getInt(const ConfigFile *config, const char *key, int def) { return config ? config->getKeyInt(kSection, key, 0, def) : def; }
    bool getBool(const ConfigFile *config, const char *key, bool def) { return config ? config->getKeyBool(kSection, key, 0, def) : def; }
    float getFloat(const ConfigFile *config, const char *key, float def) { return config ? config->getKeyFloat(kSection, key, 0, def) : def; }

    void registerFlag(bool &variable, const char *name)
    {
        DebugFlags::registerFlag(variable, kSection, name);
    }
}

void ConfigClientSkeletalAnimation::install(const ConfigFile *config, int memoryClass)
{
    int freeShaderPrimitiveFrameCountDefault = 0x1c2;
    if (memoryClass > 300)
        freeShaderPrimitiveFrameCountDefault = 900;
    if (memoryClass > 600)
        freeShaderPrimitiveFrameCountDefault = 9000;
    s_freeShaderPrimitiveFrameCount = getInt(config, "freeShaderPrimitiveFrameCount", freeShaderPrimitiveFrameCountDefault);
    s_noRenderScreenFraction = getFloat(config, "noRenderScreenFraction", 0.01f);
    s_noSkinningScreenFraction = getFloat(config, "noSkinningScreenFraction", 0.005f);
    s_batchRenderScreenFraction = getFloat(config, "batchRenderScreenFraction", 0.0625f);
    s_hardSkinningScreenFraction = getFloat(config, "hardSkinningScreenFraction", 0.25f);
    s_lod3ScreenFraction = getFloat(config, "lod3ScreenFraction", 0.05f);
    s_lod2ScreenFraction = getFloat(config, "lod2ScreenFraction", 0.1f);
    s_lod1ScreenFraction = getFloat(config, "lod1ScreenFraction", 0.2f);
    s_targetPitchClampDegrees = getFloat(config, "targetPitchClampDegrees", 45.0f);
    s_lookAtYawClampDegrees = getFloat(config, "lookAtYawClampDegrees", 70.0f);
    s_maxHeadTurnSpeed = getFloat(config, "maxHeadTurnSpeed", 600.0f);
    s_missingLodWarningThreshold = getInt(config, "missingLodWarningThreshold", 4);

    s_logStateTraversal = getBool(config, "logStateTraversal", false);
    registerFlag(s_logStateTraversal, "logStateTraversal");
    s_logActionSelection = getBool(config, "logActionSelection", false);
    registerFlag(s_logActionSelection, "logActionSelection");
    s_logAnimationLoading = getBool(config, "logAnimationLoading", false);
    registerFlag(s_logAnimationLoading, "logAnimationLoading");
    s_logAnimationLookup = getBool(config, "logAnimationLookup", false);
    registerFlag(s_logAnimationLookup, "logAnimationLookup");
    s_logSktCreateDestroy = getBool(config, "logSktCreateDestroy", false);
    registerFlag(s_logSktCreateDestroy, "logSktCreateDestroy");
    s_logStringSelectorAnimation = getBool(config, "logStringSelectorAnimation", false);
    registerFlag(s_logStringSelectorAnimation, "logStringSelectorAnimation");
    s_renderPlaybackScriptFeedback = getBool(config, "renderPlaybackScriptFeedback", false);
    registerFlag(s_renderPlaybackScriptFeedback, "renderPlaybackScriptFeedback");
    s_allowSameTrackTrumping = getBool(config, "allowSameTrackTrumping", true);
    registerFlag(s_allowSameTrackTrumping, "allowSameTrackTrumping");
    s_logSameTrackTrumping = getBool(config, "logSameTrackTrumping", false);
    registerFlag(s_logSameTrackTrumping, "logSameTrackTrumping");
    s_lodManagerEnable = getBool(config, "lodManagerEnable", true);
    s_lodManagerFirstLodCount = getFloat(config, "lodManagerFirstLodCount", 2.5f);
    s_lodManagerEveryOtherFrameSkinningCharacterCount = getInt(config, "lodManagerEveryOtherFrameSkinningCharacterCount", 10);
    s_lodManagerHardSkinningCharacterCount = getInt(config, "lodManagerHardSkinningCharacterCount", 5);
    s_skipActionGenerationFrameCount = getInt(config, "skipActionGenerationFrameCount", 0x1e);
    s_animationMaxValidReferenceCount = getInt(config, "animationMaxValidReferenceCount", 0xf);
    s_controllerMaxChannelCount = getInt(config, "controllerMaxChannelCount", 0xf);
    s_skeletonSegmentSanityCheckerEnabled = getBool(config, "skeletonSegmentSanityCheckerEnabled", false);
    s_optimizeSkinnedIndexBuffers = getBool(config, "optimizeSkinnedIndexBuffers", false);

    // the values the animation variants read
    SkeletalAnimationConfig::setAnimationMaxValidReferenceCount(s_animationMaxValidReferenceCount);
    SkeletalAnimationConfig::setSkipActionGenerationFrameCount(s_skipActionGenerationFrameCount);
    SkeletalAnimationConfig::setLogStringSelectorAnimation(s_logStringSelectorAnimation);
}

void ConfigClientSkeletalAnimation::remove()
{
    DebugFlags::unregisterFlag(s_logStateTraversal);
    DebugFlags::unregisterFlag(s_logActionSelection);
    DebugFlags::unregisterFlag(s_logAnimationLoading);
    DebugFlags::unregisterFlag(s_logAnimationLookup);
    DebugFlags::unregisterFlag(s_logSktCreateDestroy);
    DebugFlags::unregisterFlag(s_logStringSelectorAnimation);
    DebugFlags::unregisterFlag(s_renderPlaybackScriptFeedback);
    DebugFlags::unregisterFlag(s_allowSameTrackTrumping);
    DebugFlags::unregisterFlag(s_logSameTrackTrumping);
    s_freeShaderPrimitiveFrameCount = 0x1c2;
    s_noRenderScreenFraction = 0.01f;
    s_noSkinningScreenFraction = 0.005f;
    s_batchRenderScreenFraction = 0.0625f;
    s_hardSkinningScreenFraction = 0.25f;
    s_lod3ScreenFraction = 0.05f;
    s_lod2ScreenFraction = 0.1f;
    s_lod1ScreenFraction = 0.2f;
    s_targetPitchClampDegrees = 45.0f;
    s_lookAtYawClampDegrees = 70.0f;
    s_maxHeadTurnSpeed = 600.0f;
    s_missingLodWarningThreshold = 4;
    s_logStateTraversal = s_logActionSelection = s_logAnimationLoading = s_logAnimationLookup = s_logSktCreateDestroy = false;
    s_logStringSelectorAnimation = s_renderPlaybackScriptFeedback = s_logSameTrackTrumping = false;
    s_allowSameTrackTrumping = true;
    s_lodManagerEnable = true;
    s_lodManagerFirstLodCount = 2.5f;
    s_lodManagerEveryOtherFrameSkinningCharacterCount = 10;
    s_lodManagerHardSkinningCharacterCount = 5;
    s_skipActionGenerationFrameCount = 0x1e;
    s_animationMaxValidReferenceCount = 0xf;
    s_controllerMaxChannelCount = 0xf;
    s_skeletonSegmentSanityCheckerEnabled = false;
    s_optimizeSkinnedIndexBuffers = false;
}

int   ConfigClientSkeletalAnimation::getFreeShaderPrimitiveFrameCount() { return s_freeShaderPrimitiveFrameCount; }
float ConfigClientSkeletalAnimation::getNoRenderScreenFraction() { return s_noRenderScreenFraction; }
float ConfigClientSkeletalAnimation::getNoSkinningScreenFraction() { return s_noSkinningScreenFraction; }
float ConfigClientSkeletalAnimation::getBatchRenderScreenFraction() { return s_batchRenderScreenFraction; }
float ConfigClientSkeletalAnimation::getHardSkinningScreenFraction() { return s_hardSkinningScreenFraction; }
float ConfigClientSkeletalAnimation::getLod3ScreenFraction() { return s_lod3ScreenFraction; }
float ConfigClientSkeletalAnimation::getLod2ScreenFraction() { return s_lod2ScreenFraction; }
float ConfigClientSkeletalAnimation::getLod1ScreenFraction() { return s_lod1ScreenFraction; }
float ConfigClientSkeletalAnimation::getTargetPitchClampDegrees() { return s_targetPitchClampDegrees; }
float ConfigClientSkeletalAnimation::getLookAtYawClampDegrees() { return s_lookAtYawClampDegrees; }
float ConfigClientSkeletalAnimation::getMaxHeadTurnSpeed() { return s_maxHeadTurnSpeed; }
int   ConfigClientSkeletalAnimation::getMissingLodWarningThreshold() { return s_missingLodWarningThreshold; }
bool  ConfigClientSkeletalAnimation::getLogStateTraversal() { return s_logStateTraversal; }
bool  ConfigClientSkeletalAnimation::getLogActionSelection() { return s_logActionSelection; }
bool  ConfigClientSkeletalAnimation::getLogAnimationLoading() { return s_logAnimationLoading; }
bool  ConfigClientSkeletalAnimation::getLogAnimationLookup() { return s_logAnimationLookup; }
bool  ConfigClientSkeletalAnimation::getLogSktCreateDestroy() { return s_logSktCreateDestroy; }
bool  ConfigClientSkeletalAnimation::getLogStringSelectorAnimation() { return s_logStringSelectorAnimation; }
bool  ConfigClientSkeletalAnimation::getRenderPlaybackScriptFeedback() { return s_renderPlaybackScriptFeedback; }
bool  ConfigClientSkeletalAnimation::getAllowSameTrackTrumping() { return s_allowSameTrackTrumping; }
bool  ConfigClientSkeletalAnimation::getLogSameTrackTrumping() { return s_logSameTrackTrumping; }
bool  ConfigClientSkeletalAnimation::getLodManagerEnable() { return s_lodManagerEnable; }
float ConfigClientSkeletalAnimation::getLodManagerFirstLodCount() { return s_lodManagerFirstLodCount; }
int   ConfigClientSkeletalAnimation::getLodManagerEveryOtherFrameSkinningCharacterCount() { return s_lodManagerEveryOtherFrameSkinningCharacterCount; }
int   ConfigClientSkeletalAnimation::getLodManagerHardSkinningCharacterCount() { return s_lodManagerHardSkinningCharacterCount; }
int   ConfigClientSkeletalAnimation::getSkipActionGenerationFrameCount() { return s_skipActionGenerationFrameCount; }
int   ConfigClientSkeletalAnimation::getAnimationMaxValidReferenceCount() { return s_animationMaxValidReferenceCount; }
int   ConfigClientSkeletalAnimation::getControllerMaxChannelCount() { return s_controllerMaxChannelCount; }
bool  ConfigClientSkeletalAnimation::getSkeletonSegmentSanityCheckerEnabled() { return s_skeletonSegmentSanityCheckerEnabled; }
bool  ConfigClientSkeletalAnimation::getOptimizeSkinnedIndexBuffers() { return s_optimizeSkinnedIndexBuffers; }

void ConfigClientSkeletalAnimation::setAllowSameTrackTrumping(bool value) { s_allowSameTrackTrumping = value; }
void ConfigClientSkeletalAnimation::setLogStateTraversal(bool value) { s_logStateTraversal = value; }
void ConfigClientSkeletalAnimation::setLogActionSelection(bool value) { s_logActionSelection = value; }
void ConfigClientSkeletalAnimation::setControllerMaxChannelCount(int value) { s_controllerMaxChannelCount = value; }
