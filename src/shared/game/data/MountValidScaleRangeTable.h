// MountValidScaleRangeTable.h -- which creature appearances are mountable, with which seat counts and scale ranges
// (datatables/mount/valid_scale_range.iff, columns appearance_name / saddle_capacity / valid_scale_min / valid_scale_max).
//
#ifndef SWG_SHARED_GAME_DATA_MOUNTVALIDSCALERANGETABLE_H
#define SWG_SHARED_GAME_DATA_MOUNTVALIDSCALERANGETABLE_H

class CrcString;

class MountValidScaleRangeTable
{
public:
    enum MountabilityStatus
    {
        MS_creatureMountable = 0,
        MS_speciesUnmountable = 1,
        MS_speciesMountableSeatingCapacityUnsupported = 2,
        MS_speciesMountableScaleOutOfRange = 3
    };

    static void install(const char *filename);
    static void remove();
    static bool isInstalled();
    static MountabilityStatus doesCreatureSupportScaleAndSaddleCapacity(const CrcString &creatureAppearanceName, float creatureScale, int saddleCapacity);
    static int getCreatureCount();
    static const CrcString &getCreatureName(int index);
    static bool getScaleRangeForCreatureAndSaddleCapacity(const CrcString &creatureAppearanceName, int saddleCapacity, float &minimumScale, float &maximumScale);
};

#endif
