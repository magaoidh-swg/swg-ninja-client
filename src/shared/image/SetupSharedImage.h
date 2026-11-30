// SetupSharedImage.h -- sharedImage installation.
#ifndef SWG_SHAREDIMAGE_SETUPSHAREDIMAGE_H
#define SWG_SHAREDIMAGE_SETUPSHAREDIMAGE_H

class ConfigFile;

class SetupSharedImage
{
public:
    struct Data
    {
        Data() : installTargaFormat(true) {}
        bool installTargaFormat;
    };

    static void install(const ConfigFile *config, const Data &data);
    static void remove();
    static bool isInstalled();
    static bool getSample();                                                // [SharedImage] sample
};

#endif
