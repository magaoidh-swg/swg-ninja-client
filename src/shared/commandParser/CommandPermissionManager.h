// CommandPermissionManager.h -- permission hook of the CommandParser tree (sharedCommandParser).
//
#ifndef SWG_SHARED_COMMANDPARSER_COMMANDPERMISSIONMANAGER_H
#define SWG_SHARED_COMMANDPARSER_COMMANDPERMISSIONMANAGER_H

#include "Unicode.h"

class NetworkId;

class CommandPermissionManager
{
public:
    virtual ~CommandPermissionManager() {}
    // commandPath is the period-separated path down the command tree (outermost command first)
    virtual bool isCommandAllowed(const NetworkId &userId, const Unicode::String &commandPath) const = 0;
};

#endif
