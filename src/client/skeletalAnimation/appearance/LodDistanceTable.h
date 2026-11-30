// LodDistanceTable.h -- per detail level min / max camera distance (squared), loaded from a "LDTB" form; used by SkeletalAppearanceTemplate (.sat) to pick the
// skeleton / mesh level of detail.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_APPEARANCE_LODDISTANCETABLE_H
#define SWG_CLIENT_SKELETALANIMATION_APPEARANCE_LODDISTANCETABLE_H

#include <vector>

class Iff;
class IffWriter;

class LodDistanceTable
{
public:
    explicit LodDistanceTable(Iff &iff);
    ~LodDistanceTable();

    int  getDetailLevel(float distanceFromCameraSquared, int currentDetailLevel, float lodBias) const;
    void write(IffWriter &iff) const;

    int   getLevelCount() const { return m_levelCount; }
    float getMinDistanceSquared(int level) const { return (*m_levels)[static_cast<size_t>(level)].m_minDistanceSquared; }
    float getMaxDistanceSquared(int level) const { return (*m_levels)[static_cast<size_t>(level)].m_maxDistanceSquared; }

private:
    struct Level
    {
        float m_minDistanceSquared;
        float m_maxDistanceSquared;
    };
    typedef std::vector<Level> LevelVector;

    LodDistanceTable(const LodDistanceTable &);
    LodDistanceTable &operator=(const LodDistanceTable &);

    void load_0000(Iff &iff);

    LevelVector *m_levels;     // +0
    int          m_levelCount; // +4
};

#endif
