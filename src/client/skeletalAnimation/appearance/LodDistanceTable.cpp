// LodDistanceTable.cpp -- see LodDistanceTable.h.
#include "LodDistanceTable.h"

#include "IffWriter.h"
#include "SkeletalAnimationCommon.h"
#include "Tag.h"

#include <cmath>

namespace
{
    const Tag TAG_LDTB = TAG(L, D, T, B);
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_INFO = TAG(I, N, F, O);
}

// FORM LDTB, version 0000 only (any other version leaves the table empty and the form is exited, as in the release build)
LodDistanceTable::LodDistanceTable(Iff &iff) : m_levels(nullptr), m_levelCount(0)
{
    SkelIff::enterForm(iff, TAG_LDTB);
    if (iff.getCurrentName() == TAG_0000)
        load_0000(iff);
    iff.exitForm();
}

LodDistanceTable::~LodDistanceTable() { delete m_levels; }

void LodDistanceTable::load_0000(Iff &iff)
{
    SkelIff::enterForm(iff, TAG_0000);
    SkelIff::enterChunk(iff, TAG_INFO);
    m_levelCount = iff.read_int16();
    if (m_levelCount < 0)
        m_levelCount = 0;
    m_levels = new LevelVector(static_cast<size_t>(m_levelCount));
    for (int i = 0; i < m_levelCount; ++i)
    {
        Level &level = (*m_levels)[static_cast<size_t>(i)];
        const float minDistance = iff.read_float();
        level.m_minDistanceSquared = minDistance * minDistance;
        const float maxDistance = iff.read_float();
        level.m_maxDistanceSquared = maxDistance * maxDistance;
    }
    iff.exitChunk();
    iff.exitForm();
}

int LodDistanceTable::getDetailLevel(float distanceFromCameraSquared, int currentDetailLevel, float lodBias) const
{
    const int levelCount = m_levelCount;
    int index = currentDetailLevel <= levelCount - 1 ? currentDetailLevel : levelCount - 1;
    if (index < 1)
        index = 0;

    const double bias = static_cast<double>(lodBias);
    const double distance = static_cast<double>(distanceFromCameraSquared);
    const Level *level = &(*m_levels)[static_cast<size_t>(index)];

    if (distance < bias * static_cast<double>(level->m_minDistanceSquared))
    {
        // find the highest detail level (smallest index) appropriate for the distance
        for (;; --index, --level)
        {
            if (index < 0)
                return 0;
            if (bias * static_cast<double>(level->m_minDistanceSquared) < distance)
                return index;
        }
    }
    if (bias * static_cast<double>(level->m_maxDistanceSquared) < distance)
    {
        // find the lowest detail level appropriate for the distance
        for (; index < levelCount; ++index, ++level)
            if (distance < bias * static_cast<double>(level->m_maxDistanceSquared))
                return index;
        return levelCount - 1;
    }
    return index;
}

// the squares are written back as square roots
void LodDistanceTable::write(IffWriter &iff) const
{
    iff.insertForm(TAG_LDTB);
    iff.insertForm(TAG_0000);
    iff.insertChunk(TAG_INFO);
    const uint16_t count = static_cast<uint16_t>(m_levelCount);
    iff.insertChunkData<uint16_t>(count);
    for (int i = 0; i < m_levelCount; ++i)
    {
        const Level &level = (*m_levels)[static_cast<size_t>(i)];
        iff.insertChunkData(static_cast<float>(std::sqrt(level.m_minDistanceSquared)));
        iff.insertChunkData(static_cast<float>(std::sqrt(level.m_maxDistanceSquared)));
    }
    iff.exitChunk();
    iff.exitForm();
    iff.exitForm();
}
