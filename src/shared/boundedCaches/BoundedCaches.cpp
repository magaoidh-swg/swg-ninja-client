// BoundedCaches.cpp -- see BoundedCaches.h.
#include "BoundedCaches.h"

#include "ClientImprovements.h"
#include "ConfigFile.h"

bool BoundedCaches::isEnabledIn(const ConfigFile *config)
{
    if (!config)
        return false;
    return ClientImprovements::isOn(*config, "boundedCaches");                 // the shared reader of [ClientImprovements] (same keys, same defaults)
}

int BoundedCaches::dynamicIndexBufferSize(const ConfigFile *config, int def)
{
    if (!config)
        return def;
    if (config->getKeyCount("Direct3d9", "dynamicIndexBufferSize") > 0)
        return config->getKeyInt("Direct3d9", "dynamicIndexBufferSize", 0, def);
    return isEnabledIn(config) ? kImprovedDynamicIndexBufferSize : def;
}
