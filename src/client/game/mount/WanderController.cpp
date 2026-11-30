// WanderController.cpp -- see WanderController.h.
#include "WanderController.h"

#include "CellProperty.h"
#include "DynamicsCommon.h"
#include "ConfigFile.h"
#include "DebugFlags.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "Object.h"
#include "Random.h"
#include "X87Precision.h"

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>

namespace
{
    bool s_pauseWanderController = false;
    float s_minimumYaw = 0.0f;
    float s_maximumYaw = 0.0f;
    float s_minimumSpeed = 0.0f;
    float s_maximumSpeed = 0.0f;
    float s_minimumTime = 0.0f;
    float s_maximumTime = 0.0f;

    bool defaultGetTerrainHeight(const Vector &, float &)
    {
        static bool s_reported = false;
        if (!s_reported)
        {
            s_reported = true;
            FoundationDebug::reportf(FoundationDebug::RF_log, "UNIMPLEMENTED: WanderController terrain snap (TerrainObject::getInstance / getHeight): no terrain hook installed, the object is not snapped to the terrain (original)\n");
        }
        return false;
    }

    WanderController::Hooks makeDefaultHooks()
    {
        WanderController::Hooks h = {};
        h.getTerrainHeight = &defaultGetTerrainHeight;
        return h;
    }
    WanderController::Hooks s_hooks = makeDefaultHooks();

    void removeAtExit() { WanderController::remove(); }


    // fild raw ; fmul t : the exact product of a 31 bit integer and a 24 bit mantissa has up to 55 bits, so a double multiply followed by the round to float would round twice.
    // The 24 bit precision control rounds the exact product once, to nearest even.
    double productRoundedTo24Bits(int32_t raw, float t)
    {
        if (raw == 0 || t == 0.0f)
            return (raw < 0) != (std::signbit(t) != 0) ? -0.0 : 0.0;
        int exponent = 0;
        const double fraction = std::frexp(static_cast<double>(std::fabs(t)), &exponent);          // t = fraction * 2^exponent, fraction in [0.5, 1)
        const int64_t mantissa = static_cast<int64_t>(std::ldexp(fraction, 24));                    // exact: |t| = mantissa * 2^(exponent - 24)
        int64_t product = static_cast<int64_t>(raw < 0 ? -static_cast<int64_t>(raw) : static_cast<int64_t>(raw)) * mantissa;
        int bits = 0;
        for (int64_t v = product; v != 0; v >>= 1)
            ++bits;
        int shift = 0;
        if (bits > 24)
        {
            shift = bits - 24;
            const int64_t remainder = product & ((static_cast<int64_t>(1) << shift) - 1);
            const int64_t half = static_cast<int64_t>(1) << (shift - 1);
            product >>= shift;
            if (remainder > half || (remainder == half && (product & 1) != 0))
                ++product;
        }
        const double magnitude = std::ldexp(static_cast<double>(product), shift + exponent - 24);
        return ((raw < 0) != (t < 0.0f)) ? -magnitude : magnitude;
    }

    // Computes (hi - lo) * raw * 2^-31 + lo as the x87 evaluates it:  fild raw; fld hi; fsub lo; fmulp; fmul 2^-31; fadd lo; fst/fstp  (every operation is rounded
    // to the precision control; the multiplier is the float 2^-31)
    float drawBetween(float lo, float hi)
    {
        const int32_t raw = Random::random();                                                       // on the global generator
        const X87::Rounder r;
        const double range = r(static_cast<double>(hi) - static_cast<double>(lo));
        const double product = X87::precision24() ? productRoundedTo24Bits(raw, static_cast<float>(range)) : r(static_cast<double>(raw) * range);
        const double scaled = r(product * 4.656612873077393e-10);
        return static_cast<float>(r(scaled + static_cast<double>(lo)));
    }

    // ConfigFile::getKeyFloat as install sees it: the float default (fld dword [default]) when the key is missing, otherwise the double that atof
    // (called by the element getter) left in st0 -- it is NOT rounded to float on the way back.  install stores the speed / time values with fstp dword (one
    // rounding of that double, the same as the float ConfigFile::getKeyFloat), but multiplies the yaw values in the register first.
    double getKeyFloatAsReturnedInSt0(const ConfigFile &config, const char *key, float def)
    {
        if (config.getKeyCount("WanderController", key) <= 0)
            return static_cast<double>(def);
        return std::atof(config.getKeyString("WanderController", key, 0, std::string()).c_str());
    }

    // fld PI (as a float); fmul st, st(1) (the unrounded double of getKeyFloat); fmul 1/180 (as a float); fstp dword.  The product of a 24 bit
    // and a 53 bit operand is not exact in a double, so the 24 bit precision control cannot be modelled by rounding a double product (that would round twice): the
    // instructions themselves are executed, under the caller's precision control.
    float degreesToRadians(double degrees)
    {
        const float pi = 3.1415927f;
        const float oneOver180 = 0.0055555557f;
        float result = 0.0f;
        __asm
        {
            fld qword ptr [degrees]
            fld dword ptr [pi]
            fmul st, st(1)
            fmul dword ptr [oneOver180]
            fstp dword ptr [result]
            fstp st(0)
        }
        return result;
    }
}

WanderController::Hooks &WanderController::hooks() { return s_hooks; }
void WanderController::resetHooks() { s_hooks = makeDefaultHooks(); }

void WanderController::install(const ConfigFile &config)
{
    DebugFlags::registerFlag(s_pauseWanderController, "ClientGame", "pauseWanderController");
    ExitChain::add(removeAtExit, "WanderControllerNamespace::remove", 0, false);

    s_minimumYaw = degreesToRadians(getKeyFloatAsReturnedInSt0(config, "minimumYaw", -90.0f));
    s_maximumYaw = degreesToRadians(getKeyFloatAsReturnedInSt0(config, "maximumYaw", 90.0f));
    s_minimumSpeed = config.getKeyFloat("WanderController", "minimumSpeed", 0, 2.0f);
    s_maximumSpeed = config.getKeyFloat("WanderController", "maximumSpeed", 0, 5.0f);
    s_minimumTime = config.getKeyFloat("WanderController", "minimumTime", 0, 3.0f);
    s_maximumTime = config.getKeyFloat("WanderController", "maximumTime", 0, 5.0f);
}

void WanderController::remove()
{
    DebugFlags::unregisterFlag(s_pauseWanderController);
}

bool WanderController::getPauseWanderController() { return s_pauseWanderController; }
void WanderController::setPauseWanderController(bool pause) { s_pauseWanderController = pause; }
float WanderController::getMinimumYaw() { return s_minimumYaw; }
float WanderController::getMaximumYaw() { return s_maximumYaw; }
float WanderController::getMinimumSpeed() { return s_minimumSpeed; }
float WanderController::getMaximumSpeed() { return s_maximumSpeed; }
float WanderController::getMinimumTime() { return s_minimumTime; }
float WanderController::getMaximumTime() { return s_maximumTime; }

WanderController::WanderController(Object *owner)
    : Controller(owner), m_timerExpireTime(0.0f), m_timerTime(0.0f), m_speed(0.0f), m_goalPosition_w(0.0f, 0.0f, 0.0f)
{
}

WanderController::~WanderController()
{
}

float WanderController::realAlter(float elapsedTime)
{
    Controller::realAlter(elapsedTime);

    //-- face a new heading
    if (!s_pauseWanderController)
    {
        // Timer::updateZero: time += elapsed; when it reaches the expire time it is reset to zero.  fld elapsed ; fadd [+0x10] ; fst [+0x10] ; fcomp [+0xc]: the
        // stored time is the float, but the comparison uses the unrounded register sum (rounded only to the precision control), so at 53 bits a sum just below the
        // expire time that rounds up to it as a float does NOT fire.  C0 (below or unordered) skips.
        const X87::Rounder timerRounder;
        const double timerSum = timerRounder(static_cast<double>(elapsedTime) + static_cast<double>(m_timerTime));
        m_timerTime = static_cast<float>(timerSum);
        if (timerSum >= static_cast<double>(m_timerExpireTime))
        {
            m_timerTime = 0.0f;
            getOwner()->yaw_o(drawBetween(s_minimumYaw, s_maximumYaw));
            m_speed = drawBetween(s_minimumSpeed, s_maximumSpeed);
            m_timerExpireTime = drawBetween(s_minimumTime, s_maximumTime);
        }

        // move_o(Vector::unitZ * m_speed * elapsedTime): the object-space step is rotated into the parent frame by the compiler emitted copy of
        // Transform::rotate_l2p (its own summation order, see DynamicsCommon.h) and applied with Object::move_p
        const Vector delta(Vector::unitZ.x * m_speed * elapsedTime, Vector::unitZ.y * m_speed * elapsedTime, Vector::unitZ.z * m_speed * elapsedTime);
        getOwner()->move_p(ObjectDynamics::rotate_l2p_4361f0(getOwner()->getTransform_o2p(), delta));
    }

    //-- snap to the terrain
    if (getOwner()->getParentCell() == CellProperty::getWorldCellProperty())
    {
        Vector position_w = getOwner()->getPosition_w();
        if (s_hooks.getTerrainHeight(position_w, position_w.y))
            getOwner()->setPosition_w(position_w);
    }

    return 0.0f;   // AlterResult::cms_alterNextFrame
}
