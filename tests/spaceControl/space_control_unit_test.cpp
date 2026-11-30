// space_control_unit_test -- ship controllers, cameras, targeting and effect managers.  Asset free behaviour tests; the expectations come from the behaviour
// of the original (not from the implementation): layout sizes, initial preference values, the pure kernels' defining properties and constants.
#include "CockpitCamera.h"
#include "CockpitCameraDampener.h"
#include "PlayerShipTurretController.h"
#include "RemoteShipController.h"
#include "ShipControlMath.h"
#include "ShipHitEffectsManagerClient.h"
#include "SpaceControlExternals.h"
#include "Vector.h"

#include <cmath>
#include <cstdio>

namespace
{
    int g_checks = 0;
    int g_failures = 0;

    void expect(bool ok, const char *what)
    {
        ++g_checks;
        if (!ok)
        {
            ++g_failures;
            std::printf("FAIL: %s\n", what);
        }
    }

    bool approx(double a, double b, double eps = 1e-6) { return std::fabs(a - b) <= eps; }
}

int main()
{
    // layouts (operator new sizes of the original)
#if defined(_M_IX86)
    expect(sizeof(CockpitCamera) == 0x310, "CockpitCamera 0x310");
    expect(sizeof(CockpitCameraDampener) == 0x48, "CameraDampener 0x48");
    expect(sizeof(RemoteShipController) == 0x84, "RemoteShipController 0x84");
    expect(sizeof(PlayerShipTurretController) == 0x1c, "PlayerShipTurretController 0x1c");
#endif

    // initial CuiPreferences values (static initialisers)
    const SpaceControlExternals::Preferences &p = SpaceControlExternals::preferences();
    expect(approx(p.joystickDeadZone, 0.1), "joystickDeadZone 0.1");
    expect(approx(p.cockpitCameraZoomMultiplier, 1.5), "cockpitCameraZoomMultiplier 1.5");
    expect(approx(p.spaceCameraElasticity, 0.3), "spaceCameraElasticity 0.3");
    expect(approx(p.povHatSnapAngle, 3.14159265358979 / 3.0, 1e-5), "povHatSnapAngle pi/3");

    // gunner stations: seat type 4..11 -> weapon index seat - 4
    expect(PlayerShipTurretController::getWeaponIndexForGunnerStation(4) == 0, "gunner seat 4 -> weapon 0");
    expect(PlayerShipTurretController::getWeaponIndexForGunnerStation(11) == 7, "gunner seat 11 -> weapon 7");

    // hit integrity partitions 0.66 / 0.33 / 0.0
    expect(ShipHitEffectsManagerClient::getIntegrityPartition(1.0f) == 0, "integrity 1.0 -> partition 0");
    expect(ShipHitEffectsManagerClient::getIntegrityPartition(0.5f) == 1, "integrity 0.5 -> partition 1");
    expect(ShipHitEffectsManagerClient::getIntegrityPartition(0.1f) == 2, "integrity 0.1 -> partition 2");
    expect(ShipHitEffectsManagerClient::getIntegrityPartition(0.0f) == -1, "integrity 0 -> none");

    // stick axis: linear, dead zone is removed and the rest rescaled; symmetric
    expect(approx(ShipControlMath::axisCurve(0.0f, 1.0f, 0.2f), 0.0), "axisCurve(0) == 0");
    expect(approx(ShipControlMath::axisCurve(1.0f, 1.0f, 0.2f), 1.0, 1e-6), "axisCurve(1) == 1");
    expect(approx(ShipControlMath::axisCurve(0.1f, 1.0f, 0.2f), 0.0), "axisCurve inside the dead zone == 0");
    expect(approx(ShipControlMath::axisCurve(-0.6f, 1.0f, 0.2f), -ShipControlMath::axisCurve(0.6f, 1.0f, 0.2f), 1e-6), "axisCurve symmetric");

    // autopilot axis controller: pushes towards the target, saturates
    expect(ShipControlMath::axisCommand(0.0f, 1.0f, 0.0f, 1.0f, 1.0f) > 0.0, "axisCommand towards positive target");
    expect(ShipControlMath::axisCommand(0.0f, -1.0f, 0.0f, 1.0f, 1.0f) < 0.0, "axisCommand towards negative target");

    // short way round
    expect(approx(CockpitCamera::calculateMinimumDeltaAngle(0.1f, 0.3f), 0.2, 1e-5), "minimum delta small");
    expect(approx(CockpitCamera::calculateMinimumDeltaAngle(3.0f, -3.0f), 2.0 * 3.14159265358979 - 6.0, 1e-4), "minimum delta wraps over pi");
    expect(approx(CockpitCamera::clampAngleToRangePiNegPi(7.0f), 7.0 - 2.0 * 3.14159265358979, 1e-5), "clamp 7 -> 7 - 2pi");
    expect(approx(CockpitCamera::clampAngleToRangePiNegPi(-7.0f), -7.0 + 2.0 * 3.14159265358979, 1e-5), "clamp -7 -> -7 + 2pi");
    expect(approx(CockpitCamera::clampAngleToRangePiNegPi(1.0f), 1.0), "clamp in range unchanged");

    // dampener lerp: (b - a) * t + a
    const Vector v = CockpitCameraDampener::lerp(Vector(0.0f, 0.0f, 0.0f), Vector(10.0f, 20.0f, 30.0f), 0.5f);
    expect(approx(v.x, 5.0) && approx(v.y, 10.0) && approx(v.z, 15.0), "dampener lerp");

    std::printf("space_control_unit_test: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
