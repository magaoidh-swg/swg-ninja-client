// ConfigSharedObject.h -- [SharedObject] configuration values.
//
#ifndef SWG_SHARED_OBJECT_CONFIGSHAREDOBJECT_H
#define SWG_SHARED_OBJECT_CONFIGSHAREDOBJECT_H

class ConfigFile;

class ConfigSharedObject
{
public:
    static void install(const ConfigFile &config);
    static void installDefaults();                   // install(empty ConfigFile): the values the original uses without a config file

    static float getPortalScale();
    static bool  getAllowDisabledPortals();
    static float getAppearanceTemplateListKeepTime();
    static float getAppearanceTemplateListKeepEpsilon();
    static bool  getValidateCellContentsAttached();
    static bool  getValidateWorld();
    static bool  getLogCustomizationDataIssues();
    static int   getAlterSchedulerNoAlterScheduleDelay();
    static bool  getDebugAlterChecking();
    static bool  getContainerLoopChecking();
    static int   getContainerMaxDepth();
    static bool  getAllowDisallowObjectDelete();
};

#endif
