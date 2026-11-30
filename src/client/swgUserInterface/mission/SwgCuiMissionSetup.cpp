// SwgCuiMissionSetup.cpp -- see SwgCuiMissionSetup.h.
#include "SwgCuiMissionSetup.h"

#include "CuiMediatorFactory.h"
#include "CuiMissionManager.h"
#include "SwgCuiMissionBrowser.h"
#include "SwgCuiMissionDetails.h"

namespace
{
    template <typename T> void add(const char *name, const char *path, bool duplicateOnly)
    {
        if (CuiMediatorFactory::findConstructor(name))
            return;
        CuiMediatorFactory::addConstructor(name, new CuiMediatorFactory::Constructor<T>(path, duplicateOnly));
    }
}

void SwgCuiMissionSetup::installMediators()
{
    add<SwgCuiMissionBrowser>(SwgCuiMissionBrowser::MediatorName, SwgCuiMissionBrowser::PagePath, false);
    add<SwgCuiMissionDetails>(SwgCuiMissionDetails::MediatorName, SwgCuiMissionDetails::PagePath, false);
}

void SwgCuiMissionSetup::installManager() { CuiMissionManager::install(); }
void SwgCuiMissionSetup::removeManager() { CuiMissionManager::remove(); }
void SwgCuiMissionSetup::updateManager(float deltaTimeSeconds) { CuiMissionManager::update(deltaTimeSeconds); }
