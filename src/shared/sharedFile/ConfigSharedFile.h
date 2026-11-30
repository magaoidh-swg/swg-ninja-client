// ConfigSharedFile.h -- the [SharedFile] configuration values read once at startup.
#ifndef SWG_SHAREDFILE_CONFIGSHAREDFILE_H
#define SWG_SHAREDFILE_CONFIGSHAREDFILE_H

#include "SharedFileSupport.h"

class ConfigSharedFile
{
public:
    static void install();
    static bool getEnableAsynchronousLoader();
    static int  getAsynchronousLoaderPriority();
    static int  getAsynchronousLoaderCallbacksPerFrame();
    static bool getValidateIff();
    static int  getNumberOfTreeFilePreloads();
    static const char *getTreeFilePreload(int index);
};

#endif
