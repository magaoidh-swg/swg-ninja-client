// ShipTargetAppearanceManager.h -- the per chassis target reticle appearances / effects / sounds (datatables/space/ship_target_appearance.iff).
//
#ifndef SWG_CLIENT_GAME_SPACEMANAGERS_SHIPTARGETAPPEARANCEMANAGER_H
#define SWG_CLIENT_GAME_SPACEMANAGERS_SHIPTARGETAPPEARANCEMANAGER_H

#include <cstdint>

class AppearanceTemplate;
class ClientEffectTemplate;
class CrcLowerString;

class ShipTargetAppearanceManager
{
public:
    static void install();
    static void remove();

    static const AppearanceTemplate *getAppearanceTemplate(uint32_t chassisType, bool isEnemy = false);
    static const AppearanceTemplate *getAppearanceTemplateForComponent(uint32_t chassisType, bool isEnemy = false);
    static const ClientEffectTemplate *getClientEffectTemplate(uint32_t chassisType, bool isActive, bool isEnemy = false);
    static float getScale(uint32_t chassisType);
    static float getSilhouetteDistance(uint32_t chassisType);
    static bool useParentOrientation(uint32_t chassisType);
    static const CrcLowerString &getHardpointName(uint32_t chassisType);
    static const AppearanceTemplate *getAcquiredAppearanceTemplate(uint32_t chassisType);
    static const ClientEffectTemplate *getAcquiringEffectTemplate(uint32_t chassisType);

    static void playActivateSound(uint32_t chassisType);
    static void playDeactivateSoundName(uint32_t chassisType);
    static void playTargetAcquiringSoundName(uint32_t chassisType);
    static void playTargetAcquiredSoundName(uint32_t chassisType);

    // test support
    static bool isInstalled();
    static int getEntryCount();
};

#endif
