// SaddleManager.cpp -- the mount side of SaddleManager (library swg_client_game_mount): dressing and saddle attachment of mounts.  The tables, loaders and
// lookups are SaddleTables.cpp.
#include "SaddleManager.h"

#include "Appearance.h"
#include "AppearanceTemplate.h"
#include "AppearanceTemplateList.h"
#include "CreatureObject.h"
#include "CustomizationData.h"
#include "CustomizationDataProperty.h"
#include "GameObjectTypes.h"
#include "MemoryBlockManagedObject.h"
#include "RenderWorld.h"
#include "SaddleExternals.h"
#include "SkeletalAppearance2.h"
#include "SkeletalAppearanceTemplate.h"
#include "Vector.h"
#include "WearableAppearanceMap.h"

#include <cstring>

using namespace SaddleManagerNamespace;

namespace
{
    const unsigned cs_vehicleGameObjectType = 0x10000;                    // GOT_vehicle, tested with isTypeOf(type, 0x10000)
    const int cs_hoverVehicleGameObjectType = 0x10001;                    // GOT_vehicle_hover

    // TangibleObject::fetchCustomizationData: the object's CustomizationDataProperty (id 0xde36cb96) data with an added reference, or NULL
    CustomizationData *fetchCustomizationData(Object &object)
    {
        Property *const property = object.getProperty(CustomizationDataProperty::getClassPropertyId());
        if (!property)
            return nullptr;
        return static_cast<CustomizationDataProperty *>(property)->getCustomizationData();
    }

    void createAndWearWearable(CreatureObject &object, SkeletalAppearance2 &appearance, const CrcString &newAppearanceName)
    {
        Appearance *const newBaseAppearance = AppearanceTemplateList::createAppearance(newAppearanceName.getString());
        if (!newBaseAppearance)
            return;

        SkeletalAppearance2 *const newAppearance = static_cast<SkeletalAppearance2 *>(newBaseAppearance->asSkeletalAppearance2());
        if (!newAppearance)
        {
            delete newBaseAppearance;
            return;
        }

        Object *const newObject = new MemoryBlockManagedObject();
        newObject->setAppearance(newAppearance);
        appearance.wear(newObject);
        object.addAuxilliaryObject(newObject);
    }

    Object *createAndAttachAppearance(CreatureObject &object, const CrcString &attachmentHardpointName, const CrcString &newAppearanceName)
    {
        Appearance *const newAppearance = AppearanceTemplateList::createAppearance(newAppearanceName.getString());
        if (!newAppearance)
            return nullptr;

        const bool useHardpoint = std::strlen(attachmentHardpointName.getString()) > 0;
        Object *newObject = nullptr;
        if (!useHardpoint)
            newObject = new SaddleNonHardpointObject();
        else
            newObject = SaddleExternals::hooks().createHardpointObject(attachmentHardpointName);

        if (!newObject)
        {
            delete newAppearance;
            return nullptr;
        }

        // the mount's scale times the attached appearance's scale is 1.0
        if (useHardpoint)
        {
            const float creatureScale = object.getScaleFactor();
            const float attachmentScale = creatureScale > 0.0f ? 1.0f / creatureScale : 1.0f;
            newObject->setScale(Vector(attachmentScale, attachmentScale, attachmentScale));
        }

        newObject->setAppearance(newAppearance);
        RenderWorld::addObjectNotifications(*newObject);
        newObject->attachToObject_p(&object, true);
        return newObject;
    }
}


SaddleNonHardpointObject::SaddleNonHardpointObject() : Object() {}
void SaddleNonHardpointObject::scheduleForAlter() { scheduleForAlter_scheduleTopmostWorldParent(); }

const CrcString *SaddleManager::getSaddleAppearanceNameForMount(const CreatureObject &mount, int seatingCapacity, CrcString &clientDataFilename)
{
    const Appearance *const mountAppearance = mount.getAppearance();
    if (!mountAppearance)
        return nullptr;
    const AppearanceTemplate *const mountAppearanceTemplate = mountAppearance->getAppearanceTemplate();
    if (!mountAppearanceTemplate)
        return nullptr;

    // first by the appearance template name, then by the name of the primary skeleton template of a SkeletalAppearanceTemplate
    const CrcString *logicalSaddleName = getLogicalSaddleNameForMountAppearance(mountAppearanceTemplate->getCrcName());
    if (!logicalSaddleName)
    {
        const SkeletalAppearanceTemplate *const mountSat = dynamic_cast<const SkeletalAppearanceTemplate *>(mountAppearanceTemplate);
        if (!mountSat)
            return nullptr;
        const CrcString &primarySkeletonTemplateName = mountSat->getSkeletonTemplateName(mountSat->getSkeletonTemplateInfo(0));
        logicalSaddleName = getLogicalSaddleNameForMountAppearance(primarySkeletonTemplateName);
        if (!logicalSaddleName)
            return nullptr;
    }

    const CrcString *const saddleAppearanceName = getSaddleAppearanceForLogicalSaddleName(*logicalSaddleName, seatingCapacity);
    if (saddleAppearanceName)
    {
        const CrcString *const cdfName = getClientDataFilenameForLogicalSaddleName(*logicalSaddleName, seatingCapacity);
        if (cdfName)
            clientDataFilename.set(*cdfName);
    }
    return saddleAppearanceName;
}

const CrcString *SaddleManager::getRiderPoseNameForMountSeatingCapacityAndSeatIndex(const CreatureObject &mount, int seatingCapacity, int riderSeatIndex)
{
    PersistentCrcString clientDataFilename;
    const CrcString *const saddleAppearanceName = getSaddleAppearanceNameForMount(mount, seatingCapacity, clientDataFilename);
    if (!saddleAppearanceName)
        return nullptr;
    return getRiderPoseForSaddleAppearanceNameAndRiderSeatIndex(*saddleAppearanceName, riderSeatIndex);
}

void SaddleManager::addDressingToMount(CreatureObject &mount)
{
    Appearance *const baseAppearance = mount.getAppearance();
    if (!baseAppearance)
        return;
    SkeletalAppearance2 *const appearance = static_cast<SkeletalAppearance2 *>(baseAppearance->asSkeletalAppearance2());
    if (!appearance)
        return;
    const AppearanceTemplate *const wearerAppearanceTemplate = baseAppearance->getAppearanceTemplate();
    if (!wearerAppearanceTemplate)
        return;

    const WearableAppearanceMap::MapResult coveringMapResult =
        WearableAppearanceMap::getMapResultForWearableAndWearer(getDefaultCoveringLogicalAppearanceName(), wearerAppearanceTemplate->getCrcName());
    if (coveringMapResult.hasMapping() && !coveringMapResult.isWearableForbidden())
    {
        const CrcString *const coveringAppearanceName = coveringMapResult.getMappedWearableAppearanceName();
        if (coveringAppearanceName)
            createAndWearWearable(mount, *appearance, *coveringAppearanceName);
    }
}

Object *SaddleManager::addRiderSaddleToMount(CreatureObject &mount)
{
    PersistentCrcString clientDataFilename;
    const CrcString *const saddleAppearanceName = getSaddleAppearanceNameForMount(mount, 1, clientDataFilename);
    if (!saddleAppearanceName)
        return nullptr;

    const bool isVehicle = GameObjectTypes::isTypeOf(static_cast<unsigned>(mount.getGameObjectType()), cs_vehicleGameObjectType);
    const CrcString *const saddleHardpointName = isVehicle ? static_cast<const CrcString *>(&PersistentCrcString::getEmpty()) : &getSaddleHardpointName();

    Object *const newSaddleObject = createAndAttachAppearance(mount, *saddleHardpointName, *saddleAppearanceName);
    if (newSaddleObject)
    {
        if (mount.getGameObjectType() == cs_hoverVehicleGameObjectType)
        {
            // hover dynamics from the client data file of the saddle entry, and the mount's skeleton uses the saddle as its extent delegate
            Dynamics *const dynamics = SaddleExternals::hooks().createVehicleHoverDynamicsClient(*newSaddleObject, 0.0f, 0.5f, clientDataFilename.getString());
            if (dynamics)
                newSaddleObject->setDynamics(dynamics);
            if (mount.getAppearance())
            {
                SkeletalAppearance2 *const skeletalAppearance = static_cast<SkeletalAppearance2 *>(mount.getAppearance()->asSkeletalAppearance2());
                if (skeletalAppearance)
                    skeletalAppearance->setExtentDelegateObject(newSaddleObject);
            }
        }

        if (isVehicle)
        {
            // vehicles share the mount's customization variables with the visible saddle appearance
            CustomizationData *const customizationData = fetchCustomizationData(mount);
            if (customizationData)
            {
                if (newSaddleObject->getAppearance())
                    newSaddleObject->getAppearance()->setCustomizationData(customizationData);
                customizationData->release();
            }
        }
    }
    return newSaddleObject;
}

Object *SaddleManager::getSaddleObjectFromMount(Object &mount)
{
    const int childCount = mount.getNumberOfChildObjects();
    for (int i = 0; i < childCount; ++i)
    {
        Object *const child = mount.getChildObject(i);
        const CrcString *hardpointName = nullptr;
        if (SaddleExternals::hooks().getHardpointObjectName(*child, hardpointName))
        {
            if (hardpointName && *hardpointName == getSaddleHardpointName())
                return child;
        }
        else if (dynamic_cast<SaddleNonHardpointObject *>(child))
            return child;
    }
    return nullptr;
}

const Object *SaddleManager::getSaddleObjectFromMount(const Object &mount)
{
    return getSaddleObjectFromMount(const_cast<Object &>(mount));
}

