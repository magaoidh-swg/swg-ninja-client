// AnimationEnvironment.cpp -- see AnimationEnvironment.h.
#include "AnimationEnvironment.h"

const char *const AnimationEnvironment::appearanceScaleName = "apr_scale";

AnimationEnvironment::AnimationEnvironment()
    : m_skeletalAppearance(nullptr), m_namedStrings(nullptr), m_namedVectors(nullptr), m_namedInts(nullptr), m_namedFloats(nullptr),
      m_mostRecentVisibleGraphicsFrameNumber(static_cast<int>(0x80000000u))
{
}

// float map (+0x10), vector (+8), int (+0xc), string (+4)
AnimationEnvironment::~AnimationEnvironment()
{
    m_skeletalAppearance = nullptr;
    delete m_namedFloats;
    delete m_namedVectors;
    delete m_namedInts;
    delete m_namedStrings;
}

namespace
{
    // The shape shared by the eight getters: lazily create the map, lower_bound, return the stored value or insert the default.
    template <class Map, class Value>
    Value &findOrInsert(Map *&map, CrcString const &name, const Value &defaultValue)
    {
        if (!map)
            map = new Map();
        const CrcLowerString key(name);                             // a persistent copy of the lookup string
        typename Map::iterator it = map->lower_bound(key);
        if (it != map->end() && !(key < it->first))
            return it->second;
        return map->insert(it, typename Map::value_type(key, defaultValue))->second;
    }
}

const Vector &AnimationEnvironment::getConstVector(CrcString const &name) { return findOrInsert(m_namedVectors, name, Vector::zero); }
Vector       &AnimationEnvironment::getVector(CrcString const &name)      { return findOrInsert(m_namedVectors, name, Vector::zero); }
const int    &AnimationEnvironment::getConstInt(CrcString const &name)    { return findOrInsert(m_namedInts, name, 0); }
int          &AnimationEnvironment::getInt(CrcString const &name)         { return findOrInsert(m_namedInts, name, 0); }
const float  &AnimationEnvironment::getConstFloat(CrcString const &name)  { return findOrInsert(m_namedFloats, name, 0.0f); }
float        &AnimationEnvironment::getFloat(CrcString const &name)       { return findOrInsert(m_namedFloats, name, 0.0f); }
const CrcLowerString &AnimationEnvironment::getConstString(CrcString const &name) { return findOrInsert(m_namedStrings, name, CrcLowerString::getEmpty()); }
CrcLowerString       &AnimationEnvironment::getString(CrcString const &name)      { return findOrInsert(m_namedStrings, name, CrcLowerString::getEmpty()); }

// ----------------------------------------------------------------------------------------------------------------------
#define SWG_ANIM_ENV_NAME(fn, text) \
    const CrcLowerString &AnimationEnvironmentNames::fn() { static const ConstCharCrcLowerString s(text); return s; }

SWG_ANIM_ENV_NAME(locomotionVelocity, "loco_vel")
SWG_ANIM_ENV_NAME(targetDirection, "tgt_dir")
SWG_ANIM_ENV_NAME(appearanceScale, "apr_scale")
SWG_ANIM_ENV_NAME(yawDirection, "yaw_dir")
SWG_ANIM_ENV_NAME(skill, "skill")
SWG_ANIM_ENV_NAME(gender, "gender")
SWG_ANIM_ENV_NAME(riderPose, "rider_pose")
SWG_ANIM_ENV_NAME(mountedCreature, "mounted_creature")

#undef SWG_ANIM_ENV_NAME
