// WindControllers.h -- the two controllers that move an object with the wind of the client weather: a BannerController swings a child object (a banner hanging from a pole)
// about its x axis by an angle taken from the wind, a FlagController turns an object about its y axis towards the wind; both pass the wind speed on to the skeletal appearance
// (the cloth animation reads it as the desired velocity).
//
#ifndef SWG_CLIENT_OBJECTSPECIAL_WINDCONTROLLERS_H
#define SWG_CLIENT_OBJECTSPECIAL_WINDCONTROLLERS_H

#include "Controller.h"
#include "Vector.h"

namespace ClientWind
{
    typedef void (*VelocityFunction)(Vector &velocity_w);
    void setVelocityFunction(VelocityFunction function);   // binds
    Vector getVelocity();                                  // reports UNIMPLEMENTED once and returns zero while unbound

    // SkeletalAppearance2::setDesiredVelocity; replaceable for tests (default: the real call)
    typedef void (*SkeletalVelocityFunction)(void *skeletalAppearance, const Vector &velocity);
    void setSkeletalVelocityFunction(SkeletalVelocityFunction function);
}

class BannerController : public Controller
{
public:
    BannerController(Object *owner, float windScale, float angleScale, float speedLimit);
    virtual ~BannerController();                                                            // Controller::~Controller

    virtual float realAlter(float time);

    float swingAngle(const Vector &windInParentFrame) const;
    float windStrength(const Vector &windInParentFrame) const;

    float getWindScale() const { return m_windScale; }
    float getAngleScale() const { return m_angleScale; }
    float getSpeedLimit() const { return m_speedLimit; }

private:
    BannerController(const BannerController &);
    BannerController &operator=(const BannerController &);

    float m_windScale;    // +0xc
    float m_angleScale;   // +0x10
    float m_speedLimit;   // +0x14
};

class FlagController : public Controller
{
public:
    FlagController(Object *owner, float windScale, float speedLimit);
    virtual ~FlagController();

    virtual float realAlter(float time);

    float turnAngle(const Vector &windInObjectFrame) const;
    float windStrength(const Vector &windInObjectFrame) const;

    float getWindScale() const { return m_windScale; }
    float getSpeedLimit() const { return m_speedLimit; }

private:
    FlagController(const FlagController &);
    FlagController &operator=(const FlagController &);

    float m_windScale;    // +0xc
    float m_speedLimit;   // +0x10
};

#if defined(_M_IX86)
static_assert(sizeof(BannerController) == 0x18, "BannerController is 0x18 bytes");
static_assert(sizeof(FlagController) == 0x14, "FlagController is 0x14 bytes");
#endif

#endif
