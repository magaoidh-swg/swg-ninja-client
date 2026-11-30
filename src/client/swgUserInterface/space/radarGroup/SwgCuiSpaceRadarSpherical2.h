// SwgCuiSpaceRadarSpherical2.h -- the second spherical space radar ("radarSpherical2"): the blips on a round scope in front of the ship (the angle off the nose is the distance from
// the center) inside the ship readouts: two shield and two armor arcs (front / back), the speed gauge with its boost and overdrive arcs and the weapon capacitor gauge.
//
//
// Original layout (0xd0): CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 BlipPane * | +0x8c UIPage *square | +0x90 long lastCoord.x (LONG_MIN) | +0x94 long lastCoord.y (LONG_MIN) |
// +0x98 long lastSize.x | +0x9c long lastSize.y | +0xa0 vector<UIEllipse *> *frontShields | +0xa4 *backShields | +0xa8 *frontArmor | +0xac *backArmor | +0xb0 UIEffector *shieldOverDriveEffector |
// +0xb4 UIPage *shieldPage | +0xb8 bool shieldEffectorEnabled | +0xbc UIEllipse *speedCurrent | +0xc0 *speedMax | +0xc4 *speedOverdrive | +0xc8 *speedBoost | +0xcc UIEllipse *weaponCurrent.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_RADARGROUP_SWGCUISPACERADARSPHERICAL2_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_RADARGROUP_SWGCUISPACERADARSPHERICAL2_H

#include "CuiMediator.h"
#include "UIEventCallback.h"
#include "UITypes.h"

#include <vector>

class UIEffector;
class UIEllipse;
class UIPage;

class SwgCuiSpaceRadarSpherical2 : public CuiMediator, public UIEventCallback
{
public:
    class BlipPane;
    typedef std::vector<UIEllipse *> EllipseVector;

    static const char *const MediatorName;                  // "SwgCuiSpaceRadarSpherical2"

    explicit SwgCuiSpaceRadarSpherical2(UIPage &page);

    virtual void update(float deltaTimeSecs);

    // cdecl: every ellipse of the vector shows num / den (0 when den <= FLT_MIN), clamped to 0 .. 1
    static void updateEllipseVector(EllipseVector *vec, float num, float den);
    void enableShieldEffector(bool enabled);                // starts / stops the over drive effector on the shield page when the state changes
    void updateShieldEffector();                            // on while a shield holds more than its maximum
    void updateSpeedGauge();
    void updateWeaponGauge();

    // test / tool access
    BlipPane *getBlipPane() const { return m_blipPane; }
    UIPage *getPageSquare() const { return m_pageSquare; }
    const EllipseVector &getFrontShields() const { return *m_frontShields; }
    const EllipseVector &getBackShields() const { return *m_backShields; }
    const EllipseVector &getFrontArmor() const { return *m_frontArmor; }
    const EllipseVector &getBackArmor() const { return *m_backArmor; }
    UIEffector *getShieldOverDriveEffector() const { return m_shieldOverDriveEffector; }
    UIPage *getShieldPage() const { return m_shieldPage; }
    bool isShieldEffectorEnabled() const { return m_shieldEffectorEnabled; }
    UIEllipse *getSpeedCurrent() const { return m_speedBarCurrent; }
    UIEllipse *getSpeedMax() const { return m_speedBarMax; }
    UIEllipse *getSpeedOverdrive() const { return m_speedOverdrive; }
    UIEllipse *getSpeedBoost() const { return m_speedBarBoost; }
    UIEllipse *getWeaponCurrent() const { return m_weaponCurrent; }
    const UISize &getLastSize() const { return m_lastSize; }

protected:
    virtual ~SwgCuiSpaceRadarSpherical2();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiSpaceRadarSpherical2();
    SwgCuiSpaceRadarSpherical2(const SwgCuiSpaceRadarSpherical2 &);
    SwgCuiSpaceRadarSpherical2 &operator=(const SwgCuiSpaceRadarSpherical2 &);

    BlipPane *m_blipPane;                                   // +0x88
    UIPage *m_pageSquare;                                   // +0x8c
    UIPoint m_lastCoord;                                    // +0x90 (set to LONG_MIN, never read)
    UISize m_lastSize;                                      // +0x98
    EllipseVector *m_frontShields;                          // +0xa0
    EllipseVector *m_backShields;                           // +0xa4
    EllipseVector *m_frontArmor;                            // +0xa8
    EllipseVector *m_backArmor;                             // +0xac
    UIEffector *m_shieldOverDriveEffector;                  // +0xb0
    UIPage *m_shieldPage;                                   // +0xb4
    bool m_shieldEffectorEnabled;                           // +0xb8
    UIEllipse *m_speedBarCurrent;                           // +0xbc
    UIEllipse *m_speedBarMax;                               // +0xc0
    UIEllipse *m_speedOverdrive;                            // +0xc4
    UIEllipse *m_speedBarBoost;                             // +0xc8
    UIEllipse *m_weaponCurrent;                             // +0xcc
};

#endif
