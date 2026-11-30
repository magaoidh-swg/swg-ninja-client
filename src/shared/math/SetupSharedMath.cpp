// SetupSharedMath.cpp -- see SetupSharedMath.h.
#include "SetupSharedMath.h"
#include "CompressedQuaternion.h"
#include "PaletteArgb.h"
#include "PaletteArgbList.h"
#include "Transform.h"
#include "ConfigFile.h"

bool ConfigSharedMath::ms_reportRangeLoopWarnings = false;

void ConfigSharedMath::install(const ConfigFile &config)
{
    ms_reportRangeLoopWarnings = config.getKeyBool("SharedMath", "reportRangeLoopWarnings", 0, false);
}

bool ConfigSharedMath::getReportRangeLoopWarnings() { return ms_reportRangeLoopWarnings; }

void SetupSharedMath::install(const ConfigFile &config)
{
    ConfigSharedMath::install(config);
    PaletteArgb::install();
    PaletteArgbList::install();
    CompressedQuaternion::install();
    Transform::install();
}
