// SetupSharedUtilityServices.cpp -- see SetupSharedUtilityServices.h.
#include "SetupSharedUtilityServices.h"
#include "CachedFileManager.h"
#include "Callback.h"
#include "ConfigSharedUtility.h"
#include "LocalMachineOptionManager.h"
#include "OptionManager.h"
#include "WorldSnapshotReaderWriter.h"

void SetupSharedUtilityServices::installBeforeDataTables(const ConfigFile &config)
{
    OptionManager::setConfigFile(&config);                // the original's ConfigFile is process-wide (installed before this step)
    ConfigSharedUtility::install(config);
    CurrentUserOptionManager::install();
    LocalMachineOptionManager::install();
}

void SetupSharedUtilityServices::installAfterDataTables(bool allowFileCaching)
{
    WorldSnapshotReaderWriter::Node::install();
    Callback::install();
    CachedFileManager::install(allowFileCaching);
}

void SetupSharedUtilityServices::install(const ConfigFile &config, bool allowFileCaching, Step dataTableStep)
{
    installBeforeDataTables(config);
    if (dataTableStep)
        dataTableStep();                                  // DataTableManager::install(true)
    installAfterDataTables(allowFileCaching);
}
