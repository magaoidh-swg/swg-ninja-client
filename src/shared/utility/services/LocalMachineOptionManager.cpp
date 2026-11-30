// LocalMachineOptionManager.cpp / CurrentUserOptionManager -- see LocalMachineOptionManager.h.
#include "LocalMachineOptionManager.h"
#include "ExitChain.h"
#include "OptionManager.h"
#include "UtilityDiag.h"

namespace
{
    const char *const kMachineOptionsFile = "swgemu_machineoptions.iff";

    bool           s_localInstalled = false;
    OptionManager *s_localManager = 0;

    bool           s_userInstalled = false;
    OptionManager *s_userManager = 0;
    std::string    s_userFileName;
    bool           s_userVerbose = false;

    void removeLocalAtExit() { LocalMachineOptionManager::remove(); }
    void removeUserAtExit() { CurrentUserOptionManager::remove(); }

    OptionManager &local()
    {
        if (!s_localManager)
            UtilityDiag::fatal("LocalMachineOptionManager: not installed");
        return *s_localManager;
    }

    OptionManager &user()
    {
        if (!s_userManager)
            UtilityDiag::fatal("CurrentUserOptionManager: not installed");
        return *s_userManager;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
void LocalMachineOptionManager::install()
{
    s_localInstalled = true;
    s_localManager = new OptionManager();
    s_localManager->load(kMachineOptionsFile);
    ExitChain::add(&removeLocalAtExit, "LocalMachineOptionManager::remove");
}

void LocalMachineOptionManager::remove()
{
    s_localInstalled = false;
    delete s_localManager;
    s_localManager = 0;
}

bool LocalMachineOptionManager::isInstalled() { return s_localInstalled; }
OptionManager *LocalMachineOptionManager::getManager() { return s_localManager; }
const char *LocalMachineOptionManager::getFileName() { return kMachineOptionsFile; }

void LocalMachineOptionManager::save() { local().save(kMachineOptionsFile); }

void LocalMachineOptionManager::registerOption(bool &variable, const char *section, const char *name) { local().registerOption(variable, section, name); }
void LocalMachineOptionManager::registerOption(float &variable, const char *section, const char *name) { local().registerOption(variable, section, name); }
void LocalMachineOptionManager::registerOption(int &variable, const char *section, const char *name) { local().registerOption(variable, section, name); }
void LocalMachineOptionManager::registerOption(std::string &variable, const char *section, const char *name) { local().registerOption(variable, section, name); }
void LocalMachineOptionManager::registerOption(std::u16string &variable, const char *section, const char *name) { local().registerOption(variable, section, name); }
float LocalMachineOptionManager::findFloat(const char *section, const char *name, float defaultValue) { return local().findFloat(section, name, defaultValue); }

// ---------------------------------------------------------------------------------------------------------------------
void CurrentUserOptionManager::install()
{
    s_userInstalled = true;
    s_userManager = new OptionManager();
    ExitChain::add(&removeUserAtExit, "CurrentUserOptionManager::remove");
    // The original also calls DebugFlags::registerFlag(&verbose, "sharedUtility/CurrentUserOptionManager", "verbose"); the flag
    // is not registered here and lives in s_userVerbose only.
}

void CurrentUserOptionManager::remove()
{
    s_userInstalled = false;
    delete s_userManager;
    s_userManager = 0;
}

bool CurrentUserOptionManager::isInstalled() { return s_userInstalled; }
OptionManager *CurrentUserOptionManager::getManager() { return s_userManager; }
const std::string &CurrentUserOptionManager::getFileName() { return s_userFileName; }
bool CurrentUserOptionManager::getVerbose() { return s_userVerbose; }
void CurrentUserOptionManager::setVerbose(bool verbose) { s_userVerbose = verbose; }

void CurrentUserOptionManager::setFileName(const char *fileName)
{
    if (fileName && *fileName)
    {
        s_userFileName = fileName;
        user().load(s_userFileName.c_str());
    }
}

void CurrentUserOptionManager::save()
{
    if (!s_userFileName.empty())
        user().save(s_userFileName.c_str());
}

void CurrentUserOptionManager::registerOption(bool &variable, const char *section, const char *name) { user().registerOption(variable, section, name); }
void CurrentUserOptionManager::registerOption(float &variable, const char *section, const char *name) { user().registerOption(variable, section, name); }
void CurrentUserOptionManager::registerOption(int &variable, const char *section, const char *name) { user().registerOption(variable, section, name); }
void CurrentUserOptionManager::registerOption(std::string &variable, const char *section, const char *name) { user().registerOption(variable, section, name); }
void CurrentUserOptionManager::registerOption(std::u16string &variable, const char *section, const char *name) { user().registerOption(variable, section, name); }
