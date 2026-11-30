// SetupSharedIoWin.cpp -- see SetupSharedIoWin.h.
#include "SetupSharedIoWin.h"

#include "ConfigFile.h"
#include "IoWinManager.h"

namespace
{
    bool s_sample = false;
}

void ConfigSharedIoWin::install(const ConfigFile &config)
{
    s_sample = config.getKeyBool("SharedIoWin", "sample", 0, false);
}

bool ConfigSharedIoWin::getSample()
{
    return s_sample;
}

void SetupSharedIoWin::install(const ConfigFile &config)
{
    ConfigSharedIoWin::install(config);
    IoWinManager::install();
}
