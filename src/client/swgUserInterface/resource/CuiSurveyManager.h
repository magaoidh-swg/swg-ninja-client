// CuiSurveyManager.h -- the survey tool bookkeeping behind the survey window and the survey / sample actions: which tool is the current one, which resource each tool last
// surveyed, and the two requests that go to the server through the command queue.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_RESOURCE_CUISURVEYMANAGER_H
#define SWG_CLIENT_SWGUSERINTERFACE_RESOURCE_CUISURVEYMANAGER_H

#include "NetworkId.h"
#include "Unicode.h"

#include <cstddef>
#include <map>

class CuiSurveyManager
{
public:
    static void install();
    static void remove();

    static void doSurvey();
    static void doGetSample();

    static void setCurrentTool(const NetworkId &toolId);
    static const NetworkId &getCurrentTool() { return ms_currentTool; }
    static void setDefaultResourceForTool(const NetworkId &toolId, const Unicode::String &resourceName);
    static Unicode::String getDefaultResourceForTool(const NetworkId &toolId);

    // test support: the number of tools with a remembered resource
    static size_t getToolCount() { return ms_toolToResourceMap.size(); }

private:
    static NetworkId ms_currentTool;
    static std::map<NetworkId, Unicode::String> ms_toolToResourceMap;
};

#endif
