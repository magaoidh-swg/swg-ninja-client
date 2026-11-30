// SwgCuiHudSpace.h -- the space HUD: SwgCuiHud with the space window manager (radar, reticle, missile count ...) and action handler, the damage flash page, the nebula
// glow, the eject / exit station / trainer buttons shown by the ship's and the player's conditions, the "missile lock on you" warning and the per chassis / ship station
// HUD elements of datatables/space/ship_station_hud_elements.iff.
//
// Original layout (0x214 bytes): SwgCuiHud 0x1e0 | +1e0 UIPage *"DamagePage" | +1e4 UIPage * the glow copy of DamagePage | +1e8 MessageDispatch::Callback * |
//   +1ec multimap<pair<uint32 chassis, int station>, pair<std::string element, bool enabled>> * | +1f0 UIButton *"buttonEject" | +1f4 "buttonExitStation" | +1f8 "trainerButton" |
//   +1fc UIPage * the page holding buttonExitStation | +200 (0) | +204 float 3.0 the lock warning time | +208 float the time since the last lock |
//   +20c UIPage *"missileLockOnYou" | +210 UIEffector *"missileLockOnYouDeformer".
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_HUD_SWGCUIHUDSPACE_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_HUD_SWGCUIHUDSPACE_H

#include "SpaceHudHost.h"
#include "SwgCuiHud.h"

#include <map>
#include <memory>
#include <string>
#include <utility>

class CreateMissileMessage;
class SwgCuiHudActionSpace;
class SwgCuiHudWindowManagerSpace;
class UIButton;
class UIEffector;
struct ShipDamageMessage;
namespace MessageDispatch { class Callback; }

class SwgCuiHudSpace : public SwgCuiHud
{
public:
    typedef std::pair<uint32_t, int> StationKey;                                 // (chassis crc, ship station)
    typedef std::pair<std::string, bool> StationElement;                         // (page name, enabled)
    typedef std::multimap<StationKey, StationElement> StationElements;

    static const char *getPageName() { return "HudSpace"; }
    static const char *getTemplateName() { return "templateHudSpace"; }

    explicit SwgCuiHudSpace(UIPage &page);

    virtual void update(float deltaTimeSecs);

    void onShipDamage(const ShipDamageMessage &message);                         // CuiDamageManager::Messages::ShipDamage
    void onCreateMissile(const CreateMissileMessage &message);                   // Transceiver<const CreateMissileMessage &>

    // the reticle of the ship reticle window is shown while this is set (initially 1); SwgCuiAllTargetsSpace sets it every frame
    static void setShowReticle(bool show);
    static bool getShowReticle();
    static bool &getDrawStateDrivenWidgets();

    // the ship station HUD element key: the stations 4 .. 11 (the gunner seats) share the entries of station 4
    static int getStationHudKeyStation(int station);

    SwgCuiHudWindowManagerSpace *getSpaceWindowManager() const { return m_spaceWindowManager; }
    SwgCuiHudActionSpace *getSpaceActionHandler() const { return m_spaceActionHandler; }
    UIPage *getDamagePage() const { return m_damagePage; }
    UIPage *getGlowPage() const { return m_glowPage; }
    UIButton *getButtonEject() const { return m_buttonEject; }
    UIButton *getButtonExitStation() const { return m_buttonExitStation; }
    UIButton *getTrainerButton() const { return m_trainerButton; }
    UIPage *getExitStationParent() const { return m_exitStationParent; }
    UIPage *getMissileLockOnYou() const { return m_missileLockOnYou; }
    UIEffector *getMissileLockOnYouDeformer() const { return m_missileLockOnYouDeformer; }
    float getMissileLockTime() const { return m_missileLockTime; }
    float getMissileLockDuration() const { return m_missileLockDuration; }
    const StationElements &getStationElements() const { return m_stationElements; }

protected:
    virtual ~SwgCuiHudSpace();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiHudSpace(const SwgCuiHudSpace &);
    SwgCuiHudSpace &operator=(const SwgCuiHudSpace &);

    UIPage *m_damagePage;                                                        // +1e0
    UIPage *m_glowPage;                                                          // +1e4
    MessageDispatch::Callback *m_callback;                                       // +1e8
    StationElements m_stationElements;                                           // +1ec (heap allocated in the original)
    UIButton *m_buttonEject;                                                     // +1f0
    UIButton *m_buttonExitStation;                                               // +1f4
    UIButton *m_trainerButton;                                                   // +1f8
    UIPage *m_exitStationParent;                                                 // +1fc
    float m_missileLockDuration;                                                 // +204 (3.0)
    float m_missileLockTime;                                                     // +208
    UIPage *m_missileLockOnYou;                                                  // +20c
    UIEffector *m_missileLockOnYouDeformer;                                      // +210
    SwgCuiHudWindowManagerSpace *m_spaceWindowManager;                           // the window manager the HUD owns (+0x1a4 through SwgCuiHud::WindowManager)
    SwgCuiHudActionSpace *m_spaceActionHandler;                                  // the action handler the HUD owns (+0x198)
    bool m_shipDamageConnected;
};

#endif
