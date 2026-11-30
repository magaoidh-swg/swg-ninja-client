// SetupClientAnimation.h -- brings the clientAnimation playback library up.
#ifndef SWG_CLIENT_ANIMATION_SETUPCLIENTANIMATION_H
#define SWG_CLIENT_ANIMATION_SETUPCLIENTANIMATION_H

class ConfigFile;
class TreeFile;

class SetupClientAnimation
{
public:
    // `config` supplies the [ClientAnimation] keys (nullptr = defaults); `fileSystem` is the TreeFile the .pst files are read from.
    static void install(const ConfigFile *config, const TreeFile *fileSystem);
};

#endif
