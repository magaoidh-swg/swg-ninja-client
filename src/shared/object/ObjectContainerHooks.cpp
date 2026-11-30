// ObjectContainerHooks.cpp -- wires the ObjectExternals hooks that stand for the container / network id classes of this library.
//
#include "CellProperty.h"
#include "ContainedByProperty.h"
#include "Container.h"
#include "CustomizationDataProperty.h"
#include "NetworkIdManager.h"
#include "AlterScheduler.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "World.h"

namespace
{
    void addObject(Object *object) { NetworkIdManager::addObject(*object); }
    void removeObject(Object *object) { NetworkIdManager::removeObject(*object); }
    Object *getContainedBy(const ContainedByProperty *property) { return property->getContainedBy(); }

    Object *cellPropertyOwner(const CellProperty *cell) { return &const_cast<CellProperty *>(cell)->getOwner(); }

    void alterContainerProperty(Property *property, float time)
    {
        const PropertyId id = property->getPropertyId();
        if (id == PropertyIds::slottedContainer || id == PropertyIds::volumeContainer || id == PropertyIds::cellProperty || id == PropertyIds::portalProperty)
            static_cast<Container *>(property)->alter(time);
        else
            ObjectExternals::unimplemented("container property alter for a non-container property (cell / portal property alter)");
    }
}

void ObjectExternals::installContainerHooks()
{
    Hooks &h = hooks();
    h.networkIdManagerAddObject = &addObject;
    h.networkIdManagerRemoveObject = &removeObject;
    h.containedByPropertyGetContainedBy = &getContainedBy;
    h.containerPropertyAlter = &alterContainerProperty;
    h.getWorldCellProperty = &CellProperty::getWorldCellProperty;
    h.cellPropertyGetOwner = &cellPropertyOwner;                                            // CellProperty::getOwner
}

namespace
{
    void removeFromAlterScheduler(Object *object) { (void)AlterScheduler::removeObject(*object); }
    void submitToAlterScheduler(Object *object) { AlterScheduler::submitForAlter(*object); }
    void syncChildAlterTime(Object *object) { AlterScheduler::setMostRecentAlterTime(*object); }
    void initializeScheduleData(Object *object) { AlterScheduler::initializeScheduleTimeMapIterator(*object); }
    bool worldIsInstalled() { return World::isInstalled(); }
    bool worldContains(const Object *object) { return World::existsInWorld(object); }
    CustomizationData *fetchFromCustomizationDataProperty(Property *property) { return static_cast<CustomizationDataProperty *>(property)->getCustomizationData(); }
}

void ObjectExternals::installWorldHooks()
{
    Hooks &h = hooks();
    h.alterSchedulerIsInstalled = &worldIsInstalled;
    h.alterSchedulerContainsObject = &worldContains;
}

void ObjectExternals::installAlterSchedulerHooks()
{
    Hooks &h = hooks();
    h.alterSchedulerRemoveObject = &removeFromAlterScheduler;
    h.alterSchedulerSchedule = &submitToAlterScheduler;
    h.alterSchedulerSyncChild = &syncChildAlterTime;
    h.alterSchedulerInitializeScheduleData = &initializeScheduleData;
}

void ObjectExternals::installSharedObjectHooks()
{
    installContainerHooks();
    installWorldHooks();
    installAlterSchedulerHooks();
    ObjectExternals::hooks().fetchCustomizationDataFromProperty = &fetchFromCustomizationDataProperty;
}
