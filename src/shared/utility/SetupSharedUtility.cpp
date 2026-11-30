// SetupSharedUtility.cpp -- see SetupSharedUtility.h.
#include "SetupSharedUtility.h"
#include "DataTableManager.h"
#include "LocationManager.h"
#include "PooledString.h"
#include "UtilityDiag.h"

namespace { bool s_installed = false; }

void SetupSharedUtility::install()
{
    s_installed = true;
    UtilityDiag::unimplemented("SetupSharedUtility::install (SharedUtility file-cache config) not reconstructed");
    UtilityDiag::unimplemented("SetupSharedUtility::install CurrentUserOptionManager::install not reconstructed");
    UtilityDiag::unimplemented("SetupSharedUtility::install LocalMachineOptionManager::install not reconstructed");
    DataTableManager::install(true);
    UtilityDiag::unimplemented("SetupSharedUtility::install WorldSnapshotReaderWriter::Node::install not reconstructed");
    UtilityDiag::unimplemented("SetupSharedUtility::install Callback::install not reconstructed");
    UtilityDiag::unimplemented("SetupSharedUtility::install CachedFileManager::install not reconstructed");
    PooledString::install();
    LocationManager::install();
}

void SetupSharedUtility::remove()
{
    if (DataTableManager::isInstalled())
        DataTableManager::remove();
    s_installed = false;
}

bool SetupSharedUtility::isInstalled() { return s_installed; }
