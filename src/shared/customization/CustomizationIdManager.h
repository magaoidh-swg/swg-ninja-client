// CustomizationIdManager.h -- bijective map between customization variable names and their small integer ids.
//
#ifndef SWG_SHARED_CUSTOMIZATION_CUSTOMIZATIONIDMANAGER_H
#define SWG_SHARED_CUSTOMIZATION_CUSTOMIZATIONIDMANAGER_H

#include "Iff.h"
#include <string>

class CustomizationIdManager
{
public:
    static void install(const char *dataFilename);
    static void remove();
    static bool isInstalled();
    static void load(Iff &iff);                                                     // exposed for tests

    static bool mapIdToString(int id, std::string &variableName);
    static bool mapIdToString(int id, char *variableName, int bufferLength);
    static bool mapStringToId(const char *variableName, int &id);
    static int getCount();                                                          // reconstruction addition

private:
    static void load_0001(Iff &iff);
};

#endif
