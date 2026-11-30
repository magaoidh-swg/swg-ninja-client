// SetupSharedObjectCore.h -- SetupSharedObject::install, the sharedObject module initialiser, restricted to the steps that belong to the core.
//
#ifndef SWG_SHARED_OBJECT_SETUPSHAREDOBJECTCORE_H
#define SWG_SHARED_OBJECT_SETUPSHAREDOBJECTCORE_H

#include "SetupSharedObject.h"

#include <string>

class ConfigFile;

class SetupSharedObjectCore
{
public:
    struct Data
    {
        Data();   // version 0xd, objectsAlterChildrenAndContents / loadObjectTemplateCrcStringTable as the client defaults

        int version;                                    // +0, 0xd
        SetupSharedObject::SlotData slot;               // +4 .. +0xc, +0x18 (useSlotIdManager / useCustomizationIdManager)
        bool useMovementTable;                          // +0xd   (UNIMPLEMENTED install step)
        std::string movementTableFile;                  // *(+0x10)
        bool useTimedTemplates;                         // +0x14  AppearanceTemplateList::install argument 1
        bool ensureDefaultAppearanceExists;             // +0x15  AppearanceTemplateList::install argument 2
        bool objectsAlterChildrenAndContents;           // +0x1c  Object::install argument
        bool loadObjectTemplateCrcStringTable;          // +0x1d  ObjectTemplateList::install argument
        const char *pobEjectionTransformFilename;       // +0x20  PortalPropertyTemplate::install argument

        // Reconstruction glue (not in the original Data): the install steps of whose classes live in libraries that depend on this one.  The original
        // calls them directly at that point of the list; an application that links those libraries hands them in here so that they run at their original place.
        // NULL keeps the step logged as UNIMPLEMENTED.
        void (*installCustomizationData)();             // CustomizationData::install, BasicRangedIntCustomizationVariable::install
                                                        // PaletteColorCustomizationVariable::install (src/shared/customizationData)
        void (*installTrackingDynamics)();              // TrackingDynamics::install (src/shared/objectDynamics)

        void useMovementTableFile();
        void setPobEjectionTransformFilename();
    };

    static void install(const Data &data, const ConfigFile &config);
    static void installObjectTemplateCrashText();                       // public for the tests
    static void removeObjectTemplateCrashText();
    static void remove();   // runs the exit chain entries registered by the steps above (ExitChain::run)
};

#endif
