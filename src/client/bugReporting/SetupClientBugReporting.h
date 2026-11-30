// SetupClientBugReporting.h -- client bug reporting installation.
#ifndef SWG_CLIENT_BUGREPORTING_SETUPCLIENTBUGREPORTING_H
#define SWG_CLIENT_BUGREPORTING_SETUPCLIENTBUGREPORTING_H

class ConfigFile;

class SetupClientBugReporting
{
public:
    static void install(const ConfigFile *config);
};

#endif
