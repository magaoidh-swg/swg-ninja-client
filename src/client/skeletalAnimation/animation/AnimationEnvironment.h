// AnimationEnvironment.h -- AnimationEnvironment (named variable store that drives the animation selectors) and AnimationEnvironmentNames.
//
// Every getter is "find, else insert a default and return the stored value" over an ordered map keyed by CrcString::operator< (CRC first, then string):
// references stay valid for the life of the environment, which the animations rely on (they cache the address of "apr_scale", "yaw_dir"...).
//
// AnimationEnvironmentNames:
//   "loco_vel"  "tgt_dir"  "apr_scale"  "yaw_dir"
//   "skill"  "gender"  "rider_pose"  "mounted_creature"
// Each is a ConstCharCrcLowerString over a static literal.
#ifndef SWG_CLIENT_SKELETALANIMATION_ANIMATIONENVIRONMENT_H
#define SWG_CLIENT_SKELETALANIMATION_ANIMATIONENVIRONMENT_H

#include "CrcStrings.h"
#include "Vector.h"
#include <map>

class SkeletalAppearance2;

class AnimationEnvironment
{
public:
    static const char *const appearanceScaleName;     // "apr_scale"  (AnimationEnvironmentNames::appearanceScale)

    AnimationEnvironment();
    ~AnimationEnvironment();

    void                 setSkeletalAppearance(SkeletalAppearance2 &skeletalAppearance) { m_skeletalAppearance = &skeletalAppearance; }
    SkeletalAppearance2 *getSkeletalAppearance() const { return m_skeletalAppearance; }

    const Vector         &getConstVector(CrcString const &name);
    Vector               &getVector(CrcString const &name);
    const int            &getConstInt(CrcString const &name);
    int                  &getInt(CrcString const &name);
    const float          &getConstFloat(CrcString const &name);
    float                &getFloat(CrcString const &name);
    const CrcLowerString &getConstString(CrcString const &name);
    CrcLowerString       &getString(CrcString const &name);

    // convenience used by the tests / host code (not in the original: the original callers write through getFloat)
    void setConstFloat(CrcString const &name, float value) { getFloat(name) = value; }

    void setMostRecentVisibleGraphicsFrameNumber(int frameNumber) { m_mostRecentVisibleGraphicsFrameNumber = frameNumber; }
    int  getMostRecentVisibleGraphicsFrameNumber() const { return m_mostRecentVisibleGraphicsFrameNumber; }

private:
    AnimationEnvironment(const AnimationEnvironment &);
    AnimationEnvironment &operator=(const AnimationEnvironment &);

    struct KeyLess { bool operator()(const CrcLowerString &a, const CrcLowerString &b) const { return a < b; } };   // CrcString::operator<

    typedef std::map<CrcLowerString, CrcLowerString, KeyLess> StringMap;
    typedef std::map<CrcLowerString, Vector, KeyLess>         VectorMap;
    typedef std::map<CrcLowerString, int, KeyLess>            IntMap;
    typedef std::map<CrcLowerString, float, KeyLess>          FloatMap;

    SkeletalAppearance2 *m_skeletalAppearance;                 // +0
    StringMap           *m_namedStrings;                       // +4
    VectorMap           *m_namedVectors;                       // +8
    IntMap              *m_namedInts;                          // +0xc
    FloatMap            *m_namedFloats;                        // +0x10
    int                  m_mostRecentVisibleGraphicsFrameNumber;   // +0x14
};

// ----------------------------------------------------------------------------------------------------------------------
namespace AnimationEnvironmentNames
{
    const CrcLowerString &locomotionVelocity();     // "loco_vel"
    const CrcLowerString &targetDirection();        // "tgt_dir"
    const CrcLowerString &appearanceScale();        // "apr_scale"
    const CrcLowerString &yawDirection();           // "yaw_dir"
    const CrcLowerString &skill();                  // "skill"
    const CrcLowerString &gender();                 // "gender"
    const CrcLowerString &riderPose();              // "rider_pose"
    const CrcLowerString &mountedCreature();        // "mounted_creature"
}

#endif
