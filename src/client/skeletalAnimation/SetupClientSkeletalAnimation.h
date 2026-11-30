// SetupClientSkeletalAnimation.h -- install order of the clientSkeletalAnimation DATA layer (templates, skeleton templates, registries).
//
#ifndef SWG_CLIENT_SKELETALANIMATION_SETUP_H
#define SWG_CLIENT_SKELETALANIMATION_SETUP_H

class ConfigFile;

class SetupClientSkeletalAnimation
{
public:
    struct Data
    {
        bool allowLod0Skipping;                 // the first byte of the Data passed
        const ConfigFile *config;               // supplies ClientSkeletalAnimation/skipL0
        bool installAnimationVariants;          // install the animation types of animation/ (YWAT AGAT TSCL SSAT SPAT PBAT DRAT PXAT), the
                                                // AnimationPriorityMap, TransformMaskList and SkeletalAnimation (reference count limit)
        Data() : allowLod0Skipping(false), config(nullptr), installAnimationVariants(true) {}
    };

    static void install(const Data &data);      // the data layer
    static void remove();
    static bool isInstalled();
};

#endif
