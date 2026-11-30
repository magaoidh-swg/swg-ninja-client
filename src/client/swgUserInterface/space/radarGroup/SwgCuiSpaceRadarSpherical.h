// SwgCuiSpaceRadarSpherical.h -- the first spherical space radar ("radarSpherical"): the blips on a round scope in front of the ship (the angle off the nose is the distance from the
// center) inside the two shield and two armor arcs (front / back) of the ship.  The sibling of SwgCuiSpaceRadarSpherical2 without the speed and weapon gauges: its ellipses disappear
// while their value is not positive, and its blips know the group members, the mission critical objects and a cache of the objects of the last search.
//
//
// Original layout (0xbc): CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 BlipPane * | +0x8c UIPage *square | +0x90 long lastCoord.x (LONG_MIN) | +0x94 long lastCoord.y (LONG_MIN) |
// +0x98 long lastSize.x | +0x9c long lastSize.y | +0xa0 vector<UIEllipse *> *frontShields | +0xa4 *backShields | +0xa8 *frontArmor | +0xac *backArmor | +0xb0 UIEffector *shieldOverDriveEffector |
// +0xb4 UIPage *shieldPage | +0xb8 bool shieldEffectorEnabled.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_RADARGROUP_SWGCUISPACERADARSPHERICAL_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_RADARGROUP_SWGCUISPACERADARSPHERICAL_H

#include "CuiMediator.h"
#include "UIEventCallback.h"
#include "UITypes.h"

#include <vector>

class UIEffector;
class UIEllipse;
class UIPage;

class SwgCuiSpaceRadarSpherical : public CuiMediator, public UIEventCallback
{
public:
    class BlipPane;
    typedef std::vector<UIEllipse *> EllipseVector;

    static const char *const MediatorName;                  // "SwgCuiSpaceRadarSpherical"

    explicit SwgCuiSpaceRadarSpherical(UIPage &page);

    virtual void update(float deltaTimeSecs);

    // cdecl: every ellipse of the vector is visible while num and den are both positive and shows num / den (0 when den <= FLT_MIN), clamped to 0 .. 1
    static void updateEllipseVector(EllipseVector *vec, float num, float den);
    void enableShieldEffector(bool enabled);                // starts / stops the over drive effector on the shield page when the state changes
    void updateShieldEffector();                            // on while a shield holds more than its maximum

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
    const UISize &getLastSize() const { return m_lastSize; }

protected:
    virtual ~SwgCuiSpaceRadarSpherical();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiSpaceRadarSpherical();
    SwgCuiSpaceRadarSpherical(const SwgCuiSpaceRadarSpherical &);
    SwgCuiSpaceRadarSpherical &operator=(const SwgCuiSpaceRadarSpherical &);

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
};

#endif
