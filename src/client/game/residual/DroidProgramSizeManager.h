// DroidProgramSizeManager.h -- clientGame DroidProgramSizeManager: the size of every droid command program and the set of programmable droid control
// devices, read from two data tables at startup.
//
#ifndef SWG_CLIENT_GAME_RESIDUAL_DROIDPROGRAMSIZEMANAGER_H
#define SWG_CLIENT_GAME_RESIDUAL_DROIDPROGRAMSIZEMANAGER_H

#include <string>

class DroidProgramSizeManager
{
public:
    static void install();
    static void remove();                                                        // the ExitChain callback; public so the tests can run it without running the whole chain
    static int getDroidProgramSize(std::string const &droidProgramCommandName);
    static bool isDroidProgrammable(std::string const &droidControlDeviceTemplateName);

    // reconstruction-only
    static bool isInstalled();
    static int getNumberOfPrograms();               // size of the map
    static int getNumberOfProgrammableDroids();     // size of the set
    static const char *getProgramSizeFileName();
    static const char *getProgrammableDroidsFileName();
};

#endif
