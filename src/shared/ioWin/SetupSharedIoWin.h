// SetupSharedIoWin.h / ConfigSharedIoWin.h -- sharedIoWin start-up.
#ifndef SWG_SHARED_IOWIN_SETUPSHAREDIOWIN_H
#define SWG_SHARED_IOWIN_SETUPSHAREDIOWIN_H

class ConfigFile;

class ConfigSharedIoWin
{
public:
    static void install(const ConfigFile &config);
    static bool getSample();                          // no readers in the retail binary
};

class SetupSharedIoWin
{
public:
    static void install(const ConfigFile &config);
};

#endif
