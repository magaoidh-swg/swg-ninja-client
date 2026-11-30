// CuiSurveyManager.cpp -- see CuiSurveyManager.h.
#include "CuiSurveyManager.h"

#include "ClientCommandQueue.h"
#include "CuiSystemMessageManager.h"
#include "SwgCuiResourceStringIds.h"

NetworkId CuiSurveyManager::ms_currentTool;
std::map<NetworkId, Unicode::String> CuiSurveyManager::ms_toolToResourceMap;

void CuiSurveyManager::install()
{
    ms_currentTool = NetworkId::cms_invalid;
    ms_toolToResourceMap.clear();                             // the tree erase when the size is not 0
}

// the same instructions as install
void CuiSurveyManager::remove()
{
    ms_currentTool = NetworkId::cms_invalid;
    ms_toolToResourceMap.clear();
}

void CuiSurveyManager::doSurvey()
{
    if (ms_currentTool == NetworkId::cms_invalid)
    {
        CuiSystemMessageManager::sendFakeSystemMessage(SwgCuiResourceStringIds::survey_notool().localize(), false);
        return;
    }
    const std::map<NetworkId, Unicode::String>::const_iterator it = ms_toolToResourceMap.find(ms_currentTool);
    if (it == ms_toolToResourceMap.end())
    {
        CuiSystemMessageManager::sendFakeSystemMessage(SwgCuiResourceStringIds::survey_noresource().localize(), false);
        return;
    }
    ClientCommandQueue::enqueueCommand(std::string("requestSurvey"), ms_currentTool, it->second);
}

void CuiSurveyManager::doGetSample()
{
    if (ms_currentTool == NetworkId::cms_invalid)
    {
        CuiSystemMessageManager::sendFakeSystemMessage(SwgCuiResourceStringIds::survey_notool().localize(), false);
        return;
    }
    const std::map<NetworkId, Unicode::String>::const_iterator it = ms_toolToResourceMap.find(ms_currentTool);
    if (it == ms_toolToResourceMap.end())
    {
        CuiSystemMessageManager::sendFakeSystemMessage(SwgCuiResourceStringIds::survey_noresource().localize(), false);
        return;
    }
    ClientCommandQueue::enqueueCommand(std::string("requestCoreSample"), ms_currentTool, it->second);
}

void CuiSurveyManager::setCurrentTool(const NetworkId &toolId)
{
    ms_currentTool = toolId;
}

// the string assignment of the operator result; is the lower_bound + insert
void CuiSurveyManager::setDefaultResourceForTool(const NetworkId &toolId, const Unicode::String &resourceName)
{
    ms_toolToResourceMap[toolId] = resourceName;
}

Unicode::String CuiSurveyManager::getDefaultResourceForTool(const NetworkId &toolId)
{
    const std::map<NetworkId, Unicode::String>::const_iterator it = ms_toolToResourceMap.find(toolId);
    if (it != ms_toolToResourceMap.end())
        return it->second;
    return Unicode::String();                                  // the empty string
}
