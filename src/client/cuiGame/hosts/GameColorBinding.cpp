// GameColorBinding.cpp -- see GameColorBinding.h.
#include "GameColorBinding.h"

#include "SwgCuiGroundRadarColors.h"

// one reconstruction, SwgCuiGroundRadarColors::findTypeForObject (src/client/swgUserInterface/radar); this entry point forwards to it
// the two bodies were the same walk.
CuiGameColorManager::Type GameColorBinding::findTypeForObject(const Object &object, bool ignoreTarget)
{
    return SwgCuiGroundRadarColors::findTypeForObject(object, ignoreTarget);
}

UIColor GameColorBinding::findColorForObject(const Object &object, bool ignoreTarget)
{
    return CuiGameColorManager::getColorForType(findTypeForObject(object, ignoreTarget));   // colours[type]
}
