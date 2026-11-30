// SetupSharedObjectCore.cpp -- see SetupSharedObjectCore.h.
#include "SetupSharedObjectCore.h"

#include "Appearance.h"
#include "AppearanceTemplate.h"
#include "AlterScheduler.h"
#include "AppearanceTemplateList.h"
#include "CellProperty.h"
#include "ConfigSharedObject.h"
#include "CrashReportInformation.h"
#include "ExitChain.h"
#include "ExtentList.h"
#include "MemoryBlockManagedObject.h"
#include "NoRenderAppearance.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "ObjectTemplate.h"
#include "ObjectTemplateList.h"
#include "PortalPropertyTemplate.h"
#include "ScheduleData.h"

namespace
{
    // ObjectTemplate::createObject: new Object(template, NetworkId::cms_invalid)
    Object *createPlainObject(const ObjectTemplate *objectTemplate)
    {
        return new Object(objectTemplate, NetworkId::cms_invalid);
    }
}

SetupSharedObjectCore::Data::Data()
: version(13),
  slot(),
  useMovementTable(false),
  movementTableFile(),
  useTimedTemplates(false),
  ensureDefaultAppearanceExists(false),
  objectsAlterChildrenAndContents(false),
  loadObjectTemplateCrcStringTable(true),
  pobEjectionTransformFilename(nullptr),
  installCustomizationData(nullptr),
  installTrackingDynamics(nullptr)
{
}

void SetupSharedObjectCore::Data::useMovementTableFile()
{
    useMovementTable = true;
    movementTableFile = "datatables/movement/movementstates.iff";
}

void SetupSharedObjectCore::Data::setPobEjectionTransformFilename()
{
    pobEjectionTransformFilename = "datatables/pob/pob_ejection_point.iff";
}

// the exit chain entry "ObjectTemplate": CrashReportInformation::removeDynamicText of both buffers
void SetupSharedObjectCore::removeObjectTemplateCrashText()
{
    CrashReportInformation::removeDynamicText(ObjectTemplate::getConstructorCrashBuffer());
    CrashReportInformation::removeDynamicText(ObjectTemplate::getLoadFromIffCrashBuffer());
}

// ObjectTemplate::install, the step that follows ObjectTemplateList::install: the first byte of each of the two crash-report text
// buffers becomes 0, each buffer joins the dynamic crash report lines, and "ObjectTemplate" goes on the exit chain
void SetupSharedObjectCore::installObjectTemplateCrashText()
{
    ObjectTemplate::getConstructorCrashBuffer()[0] = 0;
    CrashReportInformation::addDynamicText(ObjectTemplate::getConstructorCrashBuffer());
    ObjectTemplate::getLoadFromIffCrashBuffer()[0] = 0;
    CrashReportInformation::addDynamicText(ObjectTemplate::getLoadFromIffCrashBuffer());
    ExitChain::add(&SetupSharedObjectCore::removeObjectTemplateCrashText, "ObjectTemplate", 0, false);
}

void SetupSharedObjectCore::install(const Data &data, const ConfigFile &config)
{
    ConfigSharedObject::install(config);
    ScheduleData::install();
    Appearance::install();
    AppearanceTemplateList::install(data.useTimedTemplates, data.ensureDefaultAppearanceExists);
    NoRenderAppearanceTemplate::install();
    ExtentList::install();
    ObjectExternals::installCollisionExtentHooks();   // seam only (ObjectCollisionHooks.cpp): the original calls ExtentList directly
    ObjectTemplateList::install(data.loadObjectTemplateCrcStringTable);
    SetupSharedObjectCore::installObjectTemplateCrashText();
    Object::install(data.objectsAlterChildrenAndContents);
    ObjectTemplate::setDefaultObjectFactory(&createPlainObject);
    MemoryBlockManagedObject::install();
    CellProperty::install();
    AppearanceTemplate::install();
    // The original also installs here the MemoryBlockManager pools of ContainedByProperty / SlottedContainmentProperty / VolumeContainmentProperty (pooled allocation has no
    // observable behaviour and is not reproduced), CustomizationData and the two customization variable classes (customization data
    // package: the pools and the ObjectExternals create / release hooks) and the TrackingDynamics pool (dynamics package).  Those libraries depend on this one,
    // so the application passes their installs in Data.
    if (data.installCustomizationData)
        data.installCustomizationData();
    else
        ObjectExternals::unimplemented("SetupSharedObject::install steps (customization data): not linked into this program");
    PortalPropertyTemplate::install(data.pobEjectionTransformFilename);
    if (data.installTrackingDynamics)
        data.installTrackingDynamics();
    else
        ObjectExternals::unimplemented("SetupSharedObject::install step (TrackingDynamics pool): not linked into this program");

    // slots, arrangements and the customization id manager already exist (src/shared/container): called, not duplicated
    SetupSharedObject::installSlots(data.slot);

    if (data.useMovementTable)
        ObjectExternals::unimplemented("SetupSharedObject::install step (MovementTable::install): out of scope");
    AlterScheduler::install();
    SetupSharedObject::installCustomizationIdManager(data.slot);
}

void SetupSharedObjectCore::remove()
{
    ExitChain::run();
}
