// LocalMachineOptionManager.h / CurrentUserOptionManager -- the two process-wide OptionManager instances.
#ifndef SWG_UTILITY_SERVICES_LOCALMACHINEOPTIONMANAGER_H
#define SWG_UTILITY_SERVICES_LOCALMACHINEOPTIONMANAGER_H

#include <string>

class OptionManager;

class LocalMachineOptionManager
{
public:
    static void install();
    static void remove();
    static bool isInstalled();
    static OptionManager *getManager();

    static void save();

    static void registerOption(bool &variable, const char *section, const char *name);
    static void registerOption(float &variable, const char *section, const char *name);
    static void registerOption(int &variable, const char *section, const char *name);
    static void registerOption(std::string &variable, const char *section, const char *name);
    static void registerOption(std::u16string &variable, const char *section, const char *name);
    static float findFloat(const char *section, const char *name, float defaultValue);

    static const char *getFileName();    // "swgemu_machineoptions.iff"
};

class CurrentUserOptionManager
{
public:
    static void install();
    static void remove();
    static bool isInstalled();
    static OptionManager *getManager();

    static void setFileName(const char *fileName);
    static const std::string &getFileName();
    static void save();

    static void registerOption(bool &variable, const char *section, const char *name);
    static void registerOption(float &variable, const char *section, const char *name);
    static void registerOption(int &variable, const char *section, const char *name);
    static void registerOption(std::string &variable, const char *section, const char *name);
    static void registerOption(std::u16string &variable, const char *section, const char *name);

    static bool getVerbose();                        // DebugFlag "sharedUtility/CurrentUserOptionManager" "verbose"
    static void setVerbose(bool verbose);
};

#endif
