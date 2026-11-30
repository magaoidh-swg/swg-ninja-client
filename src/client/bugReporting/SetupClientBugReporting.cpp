// SetupClientBugReporting.cpp -- see SetupClientBugReporting.h.
#include "SetupClientBugReporting.h"

#include "ClientBugReporting.h"
#include "InstallTimer.h"
#include "ToolBugReporting.h"

void SetupClientBugReporting::install(const ConfigFile *config)
{
    InstallTimer const installTimer("SetupClientBugReporting::install");

    ClientBugReporting::loadConfiguration(config);
    ClientBugReporting::install();
    ToolBugReporting::install();
}
