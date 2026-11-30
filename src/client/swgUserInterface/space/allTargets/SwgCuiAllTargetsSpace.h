// SwgCuiAllTargetsSpace.h -- the target screen of the space HUD (page "AllTargets" of the space HUD): everything SwgCuiAllTargets draws (the status windows, the reticles,
// the arrows and the waypoint arrows), plus the gun convergence point that moves the screen centre (the ship reticle), the virtual joystick trail, the target lead
// indicator, the waypoint indicators with their distance, the arrows towards the targets of the ship's gunners, the damage direction arrows, the missile target
// acquisition circle (debug flag) and the variable targeting reticle circle (option).
//
// The 2005 object is 0x124 bytes: SwgCuiAllTargets (0xdc) | +dc MessageDispatch::Callback * | +e0 map<NetworkId, DamageDirection *> * | +e4 deque<UIPage *> * (the
// unused damage direction arrows) | +e8 UIPage *DamageDirectionArrow | +ec UIImage *virtualJoystick | +f0 vector<UIImage *> * (the four trail images) | +f4 bool snap
// the trail | +f8 float deltaTime | +fc UIWidget *targetLeadIndicator | +100 UIPage *waypointIndicator | +104 UIPage *ContainerPage | +108 vector<UIPage *> waypoint
// indicators | +114 vector<UIPage *> turret target arrows | +120 UIPage *sampleArrow.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_ALLTARGETS_SWGCUIALLTARGETSSPACE_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_ALLTARGETS_SWGCUIALLTARGETSSPACE_H

#include "NetworkId.h"
#include "SwgCuiAllTargets.h"
#include "Vector.h"

#include <deque>
#include <map>
#include <vector>

class Camera;
class UIImage;
class UIWidget;
struct ShipDamageMessage;

namespace MessageDispatch
{
    class Callback;
}

class SwgCuiAllTargetsSpace : public SwgCuiAllTargets
{
public:
    // One damage direction arrow (0x14 bytes; the constructor attaches the page, the destructor detaches it)
    struct DamageDirection
    {
        DamageDirection(float timer, UIPage *page, const Vector &position_w);
        ~DamageDirection();
        float timer;                                                           // +0  seconds left
        UIPage *page;
        Vector position_w;                                                     // +8  where the attacker was
    };
    typedef std::map<NetworkId, DamageDirection *> DamageDirectionMap;

    explicit SwgCuiAllTargetsSpace(UIPage &page);

    // ---- vtable ---------------------------------------------------------------------------------------------------------------------------------------
    virtual void update(float deltaTimeSecs);
    virtual void updateTargets();
    virtual bool worldToScreen(float cameraSpace[3], const CombatHud::CameraFrame &camera, bool planetIsWorld);

    // a hit on the player's ship from `message.attacker` at its position: an arrow that is already there gets 3.3 more seconds (at most 15), else a new
    // arrow lives 3.3 seconds.  Nothing calls it in this build (see above); kept for the record and the test.
    void onShipDamage(const ShipDamageMessage &message);

    // ---- the per-frame steps (public for the test) -----------------------------------------------------------------------------------------------------
    void updateReticleAndScreenCenter(Camera &camera);
    void updateDamageDirections(Camera &camera);
    void updateWaypointIndicators(Camera &camera);
    void updateTurretTargets(Camera &camera);

    // ---- inspection (tests, the offline replay) ----------------------------------------------------------------------------------------------------------
    UIWidget *getTargetLeadIndicator() const { return m_targetLeadIndicator; }
    const std::vector<UIImage *> &getVirtualJoystickImages() const { return *m_virtualJoystickImages; }
    const std::vector<UIPage *> &getWaypointIndicators() const { return m_waypointIndicators; }
    const std::vector<UIPage *> &getTurretTargetArrows() const { return m_turretTargetArrows; }
    const DamageDirectionMap &getDamageDirections() const { return *m_damageDirections; }
    UIPage *getContainerPage() const { return m_containerPage; }
    bool getVirtualJoystickSnap() const { return m_virtualJoystickSnap; }
    float getSpaceDeltaTime() const { return m_spaceDeltaTime; }
    static float getConvergenceDistance();
    static void setConvergenceDistanceForTesting(float distance);
    static const Vector &getSmoothedLeadPosition();
    static float getVirtualJoystickOpacity();
    static bool getDrawMissileTargetAcquisition();
    static void setDrawMissileTargetAcquisition(bool draw);
    static bool getUseTargetLeadSmoothing();
    static void setUseTargetLeadSmoothing(bool use);
    // what updateTargets drew last (the circles of the missile acquisition and of the variable reticle): count, the last radius and colour (a, r, g, b)
    struct CircleRecord
    {
        int count;
        int x, y, radius;
        float a, r, g, b;
    };
    static const CircleRecord &getLastCircle();
    static void clearLastCircle();

    // the space HUD's window manager creates the screen through SpaceHud::Host::createHudMediator("SwgCuiAllTargetsSpace", page)
    static void registerHudMediator();
    static void unregisterHudMediator();

protected:
    virtual ~SwgCuiAllTargetsSpace();

private:
    SwgCuiAllTargetsSpace();
    SwgCuiAllTargetsSpace(const SwgCuiAllTargetsSpace &);
    SwgCuiAllTargetsSpace &operator=(const SwgCuiAllTargetsSpace &);

    UIPage *getDamageDirectionArrow();
    void createVirtualJoystickImages();
    void clearVirtualJoystickImages();
    void setVirtualJoystickHidden(bool hidden);
    void placeVirtualJoystick(const UIPoint &cursor, const UIPoint &center);

    MessageDispatch::Callback *m_callback;                                     // +dc
    DamageDirectionMap *m_damageDirections;                                    // +e0
    std::deque<UIPage *> *m_damageDirectionPool;                               // +e4
    UIPage *m_damageDirectionArrow;                                            // +e8
    UIImage *m_virtualJoystick;                                                // +ec
    std::vector<UIImage *> *m_virtualJoystickImages;                           // +f0
    bool m_virtualJoystickSnap;                                                // +f4
    float m_spaceDeltaTime;                                                    // +f8
    UIWidget *m_targetLeadIndicator;                                           // +fc
    UIPage *m_waypointIndicator;                                               // +100
    UIPage *m_containerPage;                                                   // +104
    std::vector<UIPage *> m_waypointIndicators;                                // +108
    std::vector<UIPage *> m_turretTargetArrows;                                // +114
    UIPage *m_sampleArrow;                                                     // +120
};

#endif
