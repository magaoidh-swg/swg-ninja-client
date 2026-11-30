// ConfigSharedObject.cpp -- see ConfigSharedObject.h.
#include "ConfigSharedObject.h"
#include "ConfigFile.h"

namespace
{
    // statics start at zero like the original .data globals until install() ran
    float s_portalScale;
    bool  s_allowDisabledPortals;
    float s_keepTime;
    float s_keepEpsilon;
    bool  s_validateCellContentsAttached;
    bool  s_validateWorld;
    bool  s_logCustomizationDataIssues;
    int   s_alterSchedulerNoAlterScheduleDelay;
    bool  s_debugAlterChecking;
    bool  s_containerLoopChecking;
    int   s_containerMaxDepth;
    bool  s_allowDisallowObjectDelete;
}

void ConfigSharedObject::install(const ConfigFile &c)
{
    static const char *const section = "SharedObject";
    static const char *const alterSection = "SharedObject/AlterScheduler";
    s_portalScale = c.getKeyFloat(section, "portalScale", 0, 1.1f);
    s_allowDisabledPortals = c.getKeyBool(section, "allowDisabledPortals", 0, false);
    s_keepTime = c.getKeyFloat(section, "appearanceTemplateListKeepTime", 0, 15.0f);
    s_keepEpsilon = c.getKeyFloat(section, "appearanceTemplateListKeepEpsilon", 0, 5.0f);
    s_validateCellContentsAttached = c.getKeyBool(section, "validateCellContentsAttached", 0, true);
    s_validateWorld = c.getKeyBool(section, "validateWorld", 0, false);
    s_logCustomizationDataIssues = c.getKeyBool(section, "logCustomizationDataIssues", 0, false);
    s_alterSchedulerNoAlterScheduleDelay = c.getKeyInt(alterSection, "alterSchedulerNoAlterScheduleDelay", 0, 0);
    s_debugAlterChecking = c.getKeyBool(section, "debugAlterChecking", 0, false);
    s_containerLoopChecking = c.getKeyBool(section, "containerLoopChecking", 0, true);
    s_containerMaxDepth = c.getKeyInt(section, "containerMaxDepth", 0, 9);
    s_allowDisallowObjectDelete = c.getKeyBool(section, "allowDisallowObjectDelete", 0, true);
}

void ConfigSharedObject::installDefaults()
{
    ConfigFile empty;
    install(empty);
}

float ConfigSharedObject::getPortalScale() { return s_portalScale; }
bool  ConfigSharedObject::getAllowDisabledPortals() { return s_allowDisabledPortals; }
float ConfigSharedObject::getAppearanceTemplateListKeepTime() { return s_keepTime; }
float ConfigSharedObject::getAppearanceTemplateListKeepEpsilon() { return s_keepEpsilon; }
bool  ConfigSharedObject::getValidateCellContentsAttached() { return s_validateCellContentsAttached; }
bool  ConfigSharedObject::getValidateWorld() { return s_validateWorld; }
bool  ConfigSharedObject::getLogCustomizationDataIssues() { return s_logCustomizationDataIssues; }
int   ConfigSharedObject::getAlterSchedulerNoAlterScheduleDelay() { return s_alterSchedulerNoAlterScheduleDelay; }
bool  ConfigSharedObject::getDebugAlterChecking() { return s_debugAlterChecking; }
bool  ConfigSharedObject::getContainerLoopChecking() { return s_containerLoopChecking; }
int   ConfigSharedObject::getContainerMaxDepth() { return s_containerMaxDepth; }
bool  ConfigSharedObject::getAllowDisallowObjectDelete() { return s_allowDisallowObjectDelete; }
