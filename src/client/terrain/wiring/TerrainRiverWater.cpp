// TerrainRiverWater::createSegments, not bit exact.  Run next to the original on
// random river paths, the quad count is identical and the corners agree within 1e-3 m (about two thirds of the quads bit identical, at most 0.000244 m off), because the float / x87
// operation order is followed loosely (single precision stores where the original stores floats, double where it keeps extended precision values).  No pre-CU terrain has a river
// with a water table, so nothing in the shipped data runs it.
#include "TerrainRiverWater.h"

#include "Terrain.h"

#include <cmath>

namespace
{
    struct V2
    {
        float x, z;
        V2() : x(0.0f), z(0.0f) {}
        V2(float newX, float newZ) : x(newX), z(newZ) {}
    };

    // normalise in place unless the length is below 1e-5 (then the vector stays as it is)
    V2 normalized(V2 v)
    {
        const float length = std::sqrt(v.z * v.z + v.x * v.x);
        if (length < 1e-05f)
            return v;
        const float inverse = 1.0f / length;
        v.x = inverse * v.x;
        v.z = inverse * v.z;
        return v;
    }

    V2 lerp(const V2 &a, const V2 &b, double t)                                // (b - a) * t + a, componentwise
    {
        return V2(static_cast<float>((static_cast<double>(b.x) - a.x) * t + a.x), static_cast<float>((static_cast<double>(b.z) - a.z) * t + a.z));
    }

    double distanceSquared(const V2 &a, const V2 &b)
    {
        const double dx = static_cast<double>(a.x) - b.x, dz = static_cast<double>(a.z) - b.z;
        return dx * dx + dz * dz;
    }

    TerrainRiverWater::Segment makeQuad(const Vector &c0, const Vector &c1, const Vector &c2, const Vector &c3, const V2 &flow)
    {
        TerrainRiverWater::Segment segment;
        segment.corner[0] = c0;
        segment.corner[1] = c1;
        segment.corner[2] = c2;
        segment.corner[3] = c3;
        segment.flowX = flow.x;
        segment.flowZ = flow.z;
        return segment;
    }
}

int TerrainRiverWater::createSegments(const swg::terrain::Affector &river, std::vector<Segment> &segments)
{
    const std::vector<swg::terrain::Vec2> &points = river.points;
    const int count = static_cast<int>(points.size());
    const float halfWidth = river.waterWidth * 0.5f;
    const float depth = river.waterDepth;
    const std::vector<std::vector<swg::terrain::Vec3> > &samples = river.heightData.segments;
    const size_t before = segments.size();
    Vector previousMinus(0.0f, 0.0f, 0.0f), previousPlus(0.0f, 0.0f, 0.0f);

    if (count < 2)
        return 0;

    for (int i = 0; i < count - 1; ++i)
    {
        const bool first = (i == 0);
        const bool last = (i == count - 2);
        const V2 p0(points[static_cast<size_t>(i)].x, points[static_cast<size_t>(i)].z);
        const V2 p1(points[static_cast<size_t>(i) + 1].x, points[static_cast<size_t>(i) + 1].z);

        //-- this segment: direction, length, the offset corners at both ends
        const V2 delta(p1.x - p0.x, p1.z - p0.z);
        const float length = std::sqrt(delta.z * delta.z + delta.x * delta.x);
        const V2 direction = normalized(delta);
        const V2 perp(-direction.z, direction.x);
        const V2 offset(perp.x * halfWidth, direction.x * halfWidth);
        const V2 aMinus(p0.x - offset.x, p0.z - offset.z);
        const V2 aPlus(offset.x + p0.x, offset.z + p0.z);
        const V2 bMinus(p1.x - offset.x, p1.z - offset.z);
        const V2 bPlus(offset.x + p1.x, offset.z + p1.z);

        //-- the segment before: its offset lines
        V2 prevEndMinus, prevEndPlus, prevStartMinus, prevStartPlus;
        float prevLength = 0.0f;
        if (!first)
        {
            const V2 previousPoint(points[static_cast<size_t>(i) - 1].x, points[static_cast<size_t>(i) - 1].z);
            const V2 prevDelta(p0.x - previousPoint.x, p0.z - previousPoint.z);
            prevLength = std::sqrt(prevDelta.z * prevDelta.z + prevDelta.x * prevDelta.x);
            const V2 previousDirection = normalized(prevDelta);
            const V2 previousPerp(-previousDirection.z, previousDirection.x);
            const V2 previousOffset(previousPerp.x * halfWidth, previousPerp.z * halfWidth);
            prevStartMinus = V2(previousPoint.x - previousOffset.x, previousPoint.z - previousOffset.z);
            prevStartPlus = V2(previousOffset.x + previousPoint.x, previousOffset.z + previousPoint.z);
            prevEndMinus = V2(p0.x - previousOffset.x, p0.z - previousOffset.z);
            prevEndPlus = V2(previousOffset.x + p0.x, previousOffset.z + p0.z);
        }

        //-- the segment after
        V2 nextStartMinus, nextStartPlus, nextEndMinus, nextEndPlus;
        float nextLength = 0.0f;
        {
            V2 p2 = p1;
            V2 nextPerp = perp;
            if (!last)
            {
                p2 = V2(points[static_cast<size_t>(i) + 2].x, points[static_cast<size_t>(i) + 2].z);
                const V2 nextDelta(p2.x - p1.x, p2.z - p1.z);
                const V2 nextDirection = normalized(nextDelta);
                nextPerp = V2(-nextDirection.z, nextDirection.x);
                nextLength = std::sqrt(nextDelta.z * nextDelta.z + nextDelta.x * nextDelta.x);
            }
            const V2 nextOffset(nextPerp.x * halfWidth, nextPerp.z * halfWidth);
            nextStartMinus = V2(p1.x - nextOffset.x, p1.z - nextOffset.z);
            nextStartPlus = V2(nextOffset.x + p1.x, nextOffset.z + p1.z);
            nextEndMinus = V2(p2.x - nextOffset.x, p2.z - nextOffset.z);
            nextEndPlus = V2(nextOffset.x + p2.x, nextOffset.z + p2.z);
        }

        //-- the corner points of the joints
        V2 startMinusLine, startMiterMinus, startPlusLine, startMiterPlus;
        if (!first)
        {
            const double t = static_cast<double>(prevLength - halfWidth) / prevLength;
            startMinusLine = lerp(prevStartMinus, prevEndMinus, t);
            startPlusLine = lerp(prevStartPlus, prevEndPlus, t);
            const V2 midMinus((prevEndMinus.x + aMinus.x) * 0.5f, (prevEndMinus.z + aMinus.z) * 0.5f);
            const V2 nMinus = normalized(V2(p0.x - midMinus.x, p0.z - midMinus.z));
            startMiterMinus = V2(p0.x - nMinus.x * halfWidth, p0.z - nMinus.z * halfWidth);
            const V2 midPlus((prevEndPlus.x + aPlus.x) * 0.5f, (prevEndPlus.z + aPlus.z) * 0.5f);
            const V2 nPlus = normalized(V2(p0.x - midPlus.x, p0.z - midPlus.z));
            startMiterPlus = V2(p0.x - nPlus.x * halfWidth, p0.z - nPlus.z * halfWidth);
        }
        else
        {
            startMinusLine = aMinus;
            startMiterMinus = aMinus;
            startPlusLine = aPlus;
            startMiterPlus = aPlus;
        }

        const float alongStart = halfWidth * (1.0f / length);
        const float alongEnd = (length - halfWidth) * (1.0f / length);
        const V2 inStartMinus(static_cast<float>((bMinus.x - aMinus.x) * alongStart + aMinus.x), static_cast<float>(alongStart * (bMinus.z - aMinus.z) + aMinus.z));
        const V2 inEndMinus(static_cast<float>((bMinus.x - aMinus.x) * alongEnd + aMinus.x), static_cast<float>(alongEnd * (bMinus.z - aMinus.z) + aMinus.z));
        const V2 inStartPlus(static_cast<float>(alongStart * (bPlus.x - aPlus.x) + aPlus.x), static_cast<float>(alongStart * (bPlus.z - aPlus.z) + aPlus.z));
        const V2 inEndPlus(static_cast<float>(alongEnd * (bPlus.x - aPlus.x) + aPlus.x), static_cast<float>(alongEnd * (bPlus.z - aPlus.z) + aPlus.z));

        V2 endMiterMinus, endNextMinus, endMiterPlus, endNextPlus;
        if (!last)
        {
            const V2 midMinus((nextStartMinus.x + bMinus.x) * 0.5f, (nextStartMinus.z + bMinus.z) * 0.5f);
            const V2 nMinus = normalized(V2(p1.x - midMinus.x, p1.z - midMinus.z));
            endMiterMinus = V2(p1.x - nMinus.x * halfWidth, p1.z - nMinus.z * halfWidth);
            const float ratio = halfWidth / nextLength;
            endNextMinus = V2(static_cast<float>((nextEndMinus.x - nextStartMinus.x) * ratio + nextStartMinus.x), static_cast<float>((nextEndMinus.z - nextStartMinus.z) * ratio + nextStartMinus.z));
            const V2 midPlus((nextStartPlus.x + bPlus.x) * 0.5f, (nextStartPlus.z + bPlus.z) * 0.5f);
            const V2 nPlus = normalized(V2(p1.x - midPlus.x, p1.z - midPlus.z));
            endMiterPlus = V2(p1.x - nPlus.x * halfWidth, p1.z - nPlus.z * halfWidth);
            endNextPlus = V2(static_cast<float>((nextEndPlus.x - nextStartPlus.x) * ratio + nextStartPlus.x), static_cast<float>((nextEndPlus.z - nextStartPlus.z) * ratio + nextStartPlus.z));
        }
        else
        {
            endMiterMinus = bMinus;
            endNextMinus = nextStartMinus;
            endMiterPlus = bPlus;
            endNextPlus = nextStartPlus;
        }

        //-- the inner side of each joint takes the middle of the two line points (the outer side keeps its miter point)
        if (!first)
        {
            if (distanceSquared(startPlusLine, inStartPlus) <= distanceSquared(startMinusLine, inStartMinus))
                startMiterPlus = V2((startPlusLine.x + inStartPlus.x) * 0.5f, (startPlusLine.z + inStartPlus.z) * 0.5f);
            else
                startMiterMinus = V2((startMinusLine.x + inStartMinus.x) * 0.5f, (startMinusLine.z + inStartMinus.z) * 0.5f);
        }
        if (!last)
        {
            if (distanceSquared(inEndPlus, endNextPlus) <= distanceSquared(inEndMinus, endNextMinus))
                endMiterPlus = V2((inEndPlus.x + endNextPlus.x) * 0.5f, (inEndPlus.z + endNextPlus.z) * 0.5f);
            else
                endMiterMinus = V2((endNextMinus.x + inEndMinus.x) * 0.5f, (endNextMinus.z + inEndMinus.z) * 0.5f);
        }

        //-- one quad per sample of the segment's height data
        const int sampleCount = static_cast<size_t>(i) < samples.size() ? static_cast<int>(samples[static_cast<size_t>(i)].size()) : 0;
        for (int j = 0; j < sampleCount; ++j)
        {
            const swg::terrain::Vec3 &sample = samples[static_cast<size_t>(i)][static_cast<size_t>(j)];
            const V2 position(sample.x, sample.z);
            V2 minus(position.x - offset.x, position.z - offset.z);
            V2 plus(offset.x + position.x, offset.z + position.z);
            const double distance = std::sqrt(distanceSquared(p0, position));
            if (static_cast<double>(halfWidth) <= distance)
            {
                if (static_cast<double>(length - halfWidth) < distance)            // the last half width of the segment blends into the next one
                {
                    const double t = ((distance + halfWidth) - length) / halfWidth;
                    minus = lerp(inEndMinus, endMiterMinus, t);
                    plus = lerp(inEndPlus, endMiterPlus, t);
                }
            }
            else                                                                   // the first half width blends from the joint with the segment before
            {
                const double t = distance / halfWidth;
                minus = lerp(startMiterMinus, inStartMinus, t);
                plus = lerp(startMiterPlus, inStartPlus, t);
            }
            const float y = sample.y - depth;
            const Vector currentMinus(minus.x, y, minus.z), currentPlus(plus.x, y, plus.z);

            if (j == 0)
            {
                if (first)                                                         // the cap upstream of the first point
                {
                    const V2 back(direction.x * halfWidth, direction.z * halfWidth);
                    const Vector capMinus(aMinus.x - back.x, y, aMinus.z - back.z);
                    const Vector capPlus(aPlus.x - back.x, y, aPlus.z - back.z);
                    segments.push_back(makeQuad(capPlus, capMinus, currentMinus, currentPlus, direction));
                }
            }
            else
                segments.push_back(makeQuad(previousPlus, previousMinus, currentMinus, currentPlus, direction));

            previousMinus = currentMinus;
            previousPlus = currentPlus;

            if (j == sampleCount - 1 && last)                                      // the cap downstream of the last point
            {
                const V2 forward(direction.x * halfWidth, direction.z * halfWidth);
                const Vector endMinus(bMinus.x + forward.x, y, bMinus.z + forward.z);
                const Vector endPlus(bPlus.x + forward.x, y, bPlus.z + forward.z);
                segments.push_back(makeQuad(previousPlus, previousMinus, endMinus, endPlus, direction));
            }
        }
    }
    return static_cast<int>(segments.size() - before);
}
