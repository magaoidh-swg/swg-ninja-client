// SetupAnimationControllers.h -- install order of the animation controller layer.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_CONTROLLER_SETUPANIMATIONCONTROLLERS_H
#define SWG_CLIENT_SKELETALANIMATION_CONTROLLER_SETUPANIMATIONCONTROLLERS_H

class ConfigFile;

class SetupAnimationControllers
{
public:
    struct Data
    {
        const ConfigFile *config;            // [ClientSkeletalAnimation] section (null: defaults)
        int               memoryClass;       // MemoryManager limit in megabytes; selects the freeShaderPrimitiveFrameCount default
        bool              installPlaybackActions;   // register the AMSG / SOAT playback action templates (needs PlaybackScriptTemplate to be installed)
        const char       *heldItemMapFileName;   // "animation/held_item_map.iff"; null skips the file
        const char       *postureMapFileName;    // "animation/posture_map.iff"; null skips the file
        bool              installConfiguration;  // false: ConfigClientSkeletalAnimation::install already ran (the complete SetupClientSkeletalAnimation::install runs it first,
                                                 // before the skeletal animation data layer that reads its values)
        Data() : config(nullptr), memoryClass(0), installPlaybackActions(true), heldItemMapFileName("animation/held_item_map.iff"), postureMapFileName("animation/posture_map.iff"),
                 installConfiguration(true) {}
    };

    static void install(const Data &data);
    static void remove();
    static bool isInstalled();

    static bool isMoving(const class AnimationEnvironment &animationEnvironment);
};

#endif
