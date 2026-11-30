// SetupClientSkeletalAnimationFull.h -- the complete SetupClientSkeletalAnimation::install of the client: the data layer, the state graph, the
// animation controllers, the mesh generators and the skeletal appearance classes, in the order the original installs them.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_APPEARANCE_SETUPCLIENTSKELETALANIMATIONFULL_H
#define SWG_CLIENT_SKELETALANIMATION_APPEARANCE_SETUPCLIENTSKELETALANIMATIONFULL_H

class ConfigFile;

class SetupClientSkeletalAnimationFull
{
public:
    struct Data
    {
        Data() : allowLod0Skipping(true), ownerProxyStitchedSkinInheritsFromSelf(false), config(nullptr), memoryClass(0) {}
        bool allowLod0Skipping;                       // byte 0
        bool ownerProxyStitchedSkinInheritsFromSelf;  // byte 1
        const ConfigFile *config;                     // [ClientSkeletalAnimation]
        int memoryClass;                              // MemoryManager::getLimit in megabytes: ConfigClientSkeletalAnimation defaults
    };

    static void install(const Data &data);
    static bool isInstalled();
};

#endif
