// ApplicationVersion.cpp -- see ApplicationVersion.h.
#include "ApplicationVersion.h"

#include <cstring>

namespace
{
    const char kOriginalMarker[] = "ApplicationVersionMarker 101 stage.119798";
    const char *s_marker = kOriginalMarker;
    const int kBrandOffset = 25;     // 0x19
    const int kBootlegOffset = 26;   // 0x1a
    const int kPublishOffset = 27;   // 0x1b
    const int kVersionOffset = 29;   // 0x1d
}

void ApplicationVersion::setMarkerForTesting(const char *marker) { s_marker = marker ? marker : kOriginalMarker; }

bool ApplicationVersion::isBranded() { return s_marker[kBrandOffset] == '1'; }
bool ApplicationVersion::isBootlegBuild() { return s_marker[kBootlegOffset] == '1'; }
bool ApplicationVersion::isPublishBuild() { return s_marker[kPublishOffset] == '1'; }

const char *ApplicationVersion::getPublicVersion()
{
    if (isBranded())
    {
        for (const char *p = s_marker + kVersionOffset; *p; ++p)
        {
            if (*p == '.')
                return p[1] != '\0' ? p + 1 : "0";
        }
    }
    return "0";
}

const char *ApplicationVersion::getInternalVersion()
{
    return isBranded() ? s_marker + kVersionOffset : "unknown.0";
}
