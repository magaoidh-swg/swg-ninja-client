// ConfigClientSkeletalAnimation.h -- the [ClientSkeletalAnimation] configuration values.
//
//   key (section ClientSkeletalAnimation)             default
//   freeShaderPrimitiveFrameCount                     450 / 900 / 9000  (by the memory class passed to install: > 300 -> 900, > 600 -> 9000)
//   noRenderScreenFraction                            0.01f
//   noSkinningScreenFraction                          0.005f
//   batchRenderScreenFraction                         0.0625f
//   hardSkinningScreenFraction                        0.25f
//   lod3ScreenFraction / lod2 / lod1                  0.05 / 0.1 / 0.2
//   targetPitchClampDegrees                           45.0f
//   lookAtYawClampDegrees                             70.0f
//   maxHeadTurnSpeed                                  600.0f
//   missingLodWarningThreshold                        4
//   logStateTraversal (DebugFlag)                     false
//   logActionSelection (DebugFlag)                    false
//   logAnimationLoading (DebugFlag)                   false
//   logAnimationLookup (DebugFlag)                    false
//   logSktCreateDestroy (DebugFlag)                   false
//   logStringSelectorAnimation (DebugFlag)            false  -> SkeletalAnimationConfig (animation/)
//   renderPlaybackScriptFeedback (DebugFlag)          false
//   allowSameTrackTrumping (DebugFlag)                true
//   logSameTrackTrumping (DebugFlag)                  false
//   lodManagerEnable                                  true
//   lodManagerFirstLodCount                           2.5f
//   lodManagerEveryOtherFrameSkinningCharacterCount   10
//   lodManagerHardSkinningCharacterCount              5
//   skipActionGenerationFrameCount                    30  -> SkeletalAnimationConfig (animation/)
//   animationMaxValidReferenceCount                   15  -> SkeletalAnimationConfig (animation/)
//   controllerMaxChannelCount                         15
//   skeletonSegmentSanityCheckerEnabled               false
//   optimizeSkinnedIndexBuffers                       false
// The original reads the float keys with ConfigFile::getKeyFloat (the last value of a repeated key wins; the default applies when the section or
// key is absent) and the bool and int keys with getKeyBool / getKeyInt.  This code reads value 0 of each key.
#ifndef SWG_CLIENT_SKELETALANIMATION_CONTROLLER_CONFIGCLIENTSKELETALANIMATION_H
#define SWG_CLIENT_SKELETALANIMATION_CONTROLLER_CONFIGCLIENTSKELETALANIMATION_H

class ConfigFile;

class ConfigClientSkeletalAnimation
{
public:
    // `config` may be null (all defaults).  `memoryClass` stands for the global (MemoryManager limit in megabytes)
    // that selects the default of freeShaderPrimitiveFrameCount.
    static void install(const ConfigFile *config, int memoryClass);
    static void remove();                                      // restores every default (test support; the original has no remove)

    static int   getFreeShaderPrimitiveFrameCount();
    static float getNoRenderScreenFraction();
    static float getNoSkinningScreenFraction();
    static float getBatchRenderScreenFraction();
    static float getHardSkinningScreenFraction();
    static float getLod3ScreenFraction();
    static float getLod2ScreenFraction();
    static float getLod1ScreenFraction();
    static float getTargetPitchClampDegrees();
    static float getLookAtYawClampDegrees();
    static float getMaxHeadTurnSpeed();
    static int   getMissingLodWarningThreshold();
    static bool  getLogStateTraversal();
    static bool  getLogActionSelection();
    static bool  getLogAnimationLoading();
    static bool  getLogAnimationLookup();
    static bool  getLogSktCreateDestroy();
    static bool  getLogStringSelectorAnimation();
    static bool  getRenderPlaybackScriptFeedback();
    static bool  getAllowSameTrackTrumping();
    static bool  getLogSameTrackTrumping();
    static bool  getLodManagerEnable();
    static float getLodManagerFirstLodCount();
    static int   getLodManagerEveryOtherFrameSkinningCharacterCount();
    static int   getLodManagerHardSkinningCharacterCount();
    static int   getSkipActionGenerationFrameCount();
    static int   getAnimationMaxValidReferenceCount();
    static int   getControllerMaxChannelCount();
    static bool  getSkeletonSegmentSanityCheckerEnabled();
    static bool  getOptimizeSkinnedIndexBuffers();

    // test support: the debug flag variables can be flipped at run time (DebugFlags)
    static void  setAllowSameTrackTrumping(bool value);
    static void  setLogStateTraversal(bool value);
    static void  setLogActionSelection(bool value);
    static void  setControllerMaxChannelCount(int value);
};

#endif
