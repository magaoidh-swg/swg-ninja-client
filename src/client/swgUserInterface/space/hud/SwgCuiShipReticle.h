// SwgCuiShipReticle.h -- the cockpit reticle of the space HUD: the selected reticle image (CuiPreferences "reticle select") kept at the screen centre, and the three arc
// gauges around it: the ship's speed (with the throttle as the tick), the weapon capacitor and the booster energy.
//
// Original layout (0x9c bytes): CuiMediator 0x84 | +84 Callback receiver | +88 CuiArcGuage *speed ("SpeedGauge") | +8c weapon ("WeaponGauge") | +90 booster ("BoosterGauge") |
//   +94 vector<UIImage *> * the reticles (the UIImage children of "Reticles") | +98 UIImage * the current reticle.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_HUD_SWGCUISHIPRETICLE_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_HUD_SWGCUISHIPRETICLE_H

#include "CuiMediator.h"

#include <vector>

class CuiArcGuage;
class UIImage;
class UIPage;

class SwgCuiShipReticle : public CuiMediator
{
public:
    explicit SwgCuiShipReticle(UIPage &page);

    virtual void update(float deltaTimeSecs);

    void setReticle(int index);                                                  // clamped to the reticles there are
    void setReticleVisible(bool visible);
    void onReticleSelectChanged();                                               // the CuiPreferences callback

    CuiArcGuage *getSpeedGauge() const { return m_speedGauge; }
    CuiArcGuage *getWeaponGauge() const { return m_weaponGauge; }
    CuiArcGuage *getBoosterGauge() const { return m_boosterGauge; }
    const std::vector<UIImage *> &getReticles() const { return m_reticles; }
    UIImage *getCurrentReticle() const { return m_currentReticle; }

    static bool &getDisableReticleInThirdPerson();

protected:
    virtual ~SwgCuiShipReticle();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiShipReticle(const SwgCuiShipReticle &);
    SwgCuiShipReticle &operator=(const SwgCuiShipReticle &);

    CuiArcGuage *createGauge(const char *name);

    CuiArcGuage *m_speedGauge;                                                   // +88
    CuiArcGuage *m_weaponGauge;                                                  // +8c
    CuiArcGuage *m_boosterGauge;                                                 // +90
    std::vector<UIImage *> m_reticles;                                           // +94
    UIImage *m_currentReticle;                                                   // +98
};

#endif
