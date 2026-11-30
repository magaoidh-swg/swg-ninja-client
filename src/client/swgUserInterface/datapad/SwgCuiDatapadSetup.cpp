// SwgCuiDatapadSetup.cpp -- see SwgCuiDatapadSetup.h.
#include "SwgCuiDatapadSetup.h"

#include "CuiMediatorFactory.h"
#include "SwgCuiDataStorage.h"
#include "SwgCuiLocations.h"
#include "SwgCuiPlanetMap.h"
#include "SwgCuiQuestJournal.h"
#include "SwgCuiWaypointMonitorBox.h"

namespace
{
    template <class T> void add(bool duplicateOnly)
    {
        if (CuiMediatorFactory::findConstructor(T::MediatorName))
            return;
        CuiMediatorFactory::addConstructor(T::MediatorName, new CuiMediatorFactory::Constructor<T>(T::PagePath, duplicateOnly));
    }
}

void SwgCuiDatapadSetup::registerMediators()
{
    add<SwgCuiLocations>(false);
    add<SwgCuiDataStorage>(true);
    add<SwgCuiWaypointMonitorBox>(true);
    add<SwgCuiPlanetMap>(true);
    add<SwgCuiQuestJournal>(true);
}
