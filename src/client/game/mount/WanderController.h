// WanderController.h -- a Controller that makes an object wander over the terrain (a debugging / test controller of the
// clientGame controller library).
//
//   WanderController::install  InstallTimer "WanderController::install" (profiling only), DebugFlags::registerFlag("ClientGame",
//            "pauseWanderController"), ExitChain::add("WanderControllerNamespace::remove": DebugFlags::unregisterFlag), then the [WanderController]
//            config keys (defaults in brackets): minimumYaw [-90] / maximumYaw [90] converted to radians (PI * degrees * (1/180), x87), minimumSpeed [2], maximumSpeed [5],
//            minimumTime [3], maximumTime [5]
//   constructor(Object *owner): Controller(owner), then zeroes +0xc .. +0x20
//   destructor: Controller::~Controller
//   vtable: [0] the destructor, [1] conclude ... [5] realAlter(float elapsedTime)
// Layout: Controller (0xc) | +0xc float m_timer.expireTime | +0x10 float m_timer.time | +0x14 float m_speed | +0x18 Vector m_goalPosition_w (never used) = 0x24 bytes.
#ifndef SWG_CLIENT_GAME_MOUNT_WANDERCONTROLLER_H
#define SWG_CLIENT_GAME_MOUNT_WANDERCONTROLLER_H

#include "Controller.h"
#include "Vector.h"
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class ConfigFile;

class WanderController : public Controller
{
public:
    // The terrain facade (TerrainObject::getInstance->getHeight(position, height)) belongs to the terrain library; the hook returns false
    // when there is no terrain object or the height cannot be determined.  Default: UNIMPLEMENTED log once, false.
    struct Hooks
    {
        bool (*getTerrainHeight)(const Vector &position_w, float &height);
    };
    static Hooks &hooks();
    static void resetHooks();

    static void install(const ConfigFile &config);
    static void remove();
    static bool getPauseWanderController();                     // debug flag "ClientGame" / "pauseWanderController"
    static void setPauseWanderController(bool pause);

    // the values install() read (accessors for the tests)
    static float getMinimumYaw();
    static float getMaximumYaw();
    static float getMinimumSpeed();
    static float getMaximumSpeed();
    static float getMinimumTime();
    static float getMaximumTime();

    explicit WanderController(Object *owner);
    virtual ~WanderController();

    float getTimerExpireTime() const { return m_timerExpireTime; }
    float getTimerTime() const { return m_timerTime; }
    float getSpeed() const { return m_speed; }
    // test access (not in the original): places the timer at a chosen state so the differential test can reach the rounding edge of realAlter
    void setTimerForTest(float expireTime, float time) { m_timerExpireTime = expireTime; m_timerTime = time; }

protected:
    virtual float realAlter(float elapsedTime);

private:
    WanderController();
    WanderController(const WanderController &);
    WanderController &operator=(const WanderController &);

    float m_timerExpireTime;   // +0xc  (Timer::m_expireTime)
    float m_timerTime;         // +0x10 (Timer::m_time)
    float m_speed;             // +0x14
    Vector m_goalPosition_w;   // +0x18
};

SWG_ORIGINAL_LAYOUT(sizeof(WanderController) == 0x24, "WanderController is 0x24 bytes (Controller 0xc + timer 8 + speed 4 + Vector 0xc)");

#endif
