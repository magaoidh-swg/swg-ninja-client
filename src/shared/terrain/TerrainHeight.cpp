// TerrainHeight.cpp -- exact point height evaluation of the layer tree.
#include "Terrain.h"
#include <cfloat>
#include <cmath>
#include <cstdio>

namespace swg { namespace terrain {

namespace {

inline float sqr(float v) { return v * v; }
inline float lerp(float a, float b, float t) { return a + (b - a) * t; }

inline float feather(int fn, float t)
{
    switch (fn)
    {
    case FF_easeIn: return t * t;
    case FF_easeOut: return std::sqrt(t);
    case FF_easeInOut: return (3.0f - (2.0f * t)) * t * t;
    default: return t;
    }
}

// Filter.cpp computeFeatheredInterpolant
inline float featheredInterpolant(float minimum, float value, float maximum, float featherIn)
{
    if (!(value > minimum && value < maximum)) return 0.0f;
    const float fe = featherIn * (maximum - minimum) * 0.5f;
    if (value < minimum + fe) return (value - minimum) / fe;
    if (value > maximum - fe) return (maximum - value) / fe;
    return 1.0f;
}

} // namespace

// ---- boundaries ------------------------------------------------------------------------------------------------------
float Boundary::isWithin(float worldX, float worldZ) const
{
    switch (kind)
    {
    case Circle:
    {
        const float distanceSquared = sqr(cx - worldX) + sqr(cz - worldZ);
        const float radiusSquared = radius * radius;
        if (distanceSquared > radiusSquared) return 0.0f;
        const float inner = sqr(radius * (1 - featherDistance));
        if (distanceSquared <= inner) return 1.0f;
        return 1.0f - ((distanceSquared - inner) / (radiusSquared - inner));
    }
    case Rectangle:
    {
        if (!rect.contains(worldX, worldZ)) return 0.0f;
        if (featherDistance == 0.0f) return 1.0f;
        if (innerRect.contains(worldX, worldZ)) return 1.0f;
        const float left = worldX - rect.x0, right = rect.x1 - worldX, top = worldZ - rect.z0, bottom = rect.z1 - worldZ;
        const float w = std::fabs(rect.x1 - rect.x0), h = std::fabs(rect.z1 - rect.z0);
        const float fe = 0.5f * (w < h ? w : h) * featherDistance;
        float distance = fe;
        if (left < distance) distance = left;
        if (right < distance) distance = right;
        if (top < distance) distance = top;
        if (bottom < distance) distance = bottom;
        return distance / fe;
    }
    case Polygon:
    {
        if (!rect.contains(worldX, worldZ)) return 0.0f;
        bool in = false;
        const int n = (int)points.size();
        int i, j;
        for (i = 0, j = n - 1; i < n; j = i++)
            if ((((points[i].z <= worldZ) && (worldZ < points[j].z)) || ((points[j].z <= worldZ) && (worldZ < points[i].z))) &&
                (worldX < (points[j].x - points[i].x) * (worldZ - points[i].z) / (points[j].z - points[i].z) + points[i].x))
                in = !in;
        if (!in) return 0.0f;
        if (featherDistance == 0.0f) return 1.0f;
        const float featherSq = sqr(featherDistance);
        float distSq = featherSq;
        for (i = 0; i < n; ++i)
        {
            const float d = sqr(worldX - points[i].x) + sqr(worldZ - points[i].z);
            if (d < distSq) distSq = d;
        }
        for (i = 0, j = n - 1; i < n; j = i++)
        {
            const float x1 = points[j].x, y1 = points[j].z, x2 = points[i].x, y2 = points[i].z;
            const float u = ((worldX - x1) * (x2 - x1) + (worldZ - y1) * (y2 - y1)) / (sqr(x1 - x2) + sqr(y1 - y2));
            if (u >= 0 && u <= 1)
            {
                const float x = x1 + u * (x2 - x1), y = y1 + u * (y2 - y1);
                const float d = sqr(worldX - x) + sqr(worldZ - y);
                if (d < distSq) distSq = d;
            }
        }
        // WithinEpsilonInclusive(featherSq, distSq, 0.0001f)
        if (!(distSq >= featherSq - 0.0001f && distSq <= featherSq + 0.0001f)) return std::sqrt(distSq) / featherDistance;
        return 1.0f;
    }
    case Polyline:
    {
        if (!rect.contains(worldX, worldZ)) return 0.0f;
        const float widthSq = sqr(width);
        float distSq = widthSq;
        const int n = (int)points.size();
        for (int i = 0; i < n; ++i)
        {
            const float d = sqr(worldX - points[i].x) + sqr(worldZ - points[i].z);
            if (d < distSq) distSq = d;
        }
        for (int i = 0; i < n - 1; ++i)
        {
            const float x1 = points[i].x, y1 = points[i].z, x2 = points[i + 1].x, y2 = points[i + 1].z;
            const float u = ((worldX - x1) * (x2 - x1) + (worldZ - y1) * (y2 - y1)) / (sqr(x2 - x1) + sqr(y2 - y1));
            if (u >= 0 && u <= 1)
            {
                const float x = x1 + u * (x2 - x1), y = y1 + u * (y2 - y1);
                const float d = sqr(worldX - x) + sqr(worldZ - y);
                if (d < distSq) distSq = d;
            }
        }
        if (distSq < widthSq)
        {
            const float nf = width * (1.0f - featherDistance);
            if (distSq < sqr(nf)) return 1.0f;
            return 1.0f - (std::sqrt(distSq) - nf) / (width - nf);
        }
        return 0.0f;
    }
    }
    return 0.0f;
}

// ---- evaluator -------------------------------------------------------------------------------------------------------
struct HeightEval
{
    const Terrain &t;
    uint32_t flags = 0;
    float height = 0.0f;
    float x, z;
    std::string *log = nullptr;     // optional trace (Terrain::traceHeight)
    int logDepth = 0;

    HeightEval(const Terrain &terrain, float wx, float wz) : t(terrain), x(wx), z(wz) {}

    float filterAmount(const Filter &f)
    {
        switch (f.kind)
        {
        case Filter::Height:
            return featheredInterpolant(f.low, height, f.high, f.featherDistance);
        case Filter::Fractal:
        {
            auto it = t.fractals_.find(f.familyId);
            if (it == t.fractals_.end())
            {
                flags |= HF_missingFractal;
                return 1.0f;
            }
            return featheredInterpolant(f.low, f.scaleY * it->second.fractal.getValue(x, z), f.high, f.featherDistance);
        }
        case Filter::Slope: flags |= HF_slopeFilter; return 1.0f;
        case Filter::Direction: flags |= HF_directionFilter; return 1.0f;
        case Filter::Shader: flags |= HF_shaderFilter; return 1.0f;
        case Filter::Bitmap: flags |= HF_bitmapFilter; return 1.0f;
        }
        return 1.0f;
    }

    // AffectorBoundaryPoly::FindData / find()
    struct FindData { float height = 0, distanceToCenter = 0, t = 0, length = 0; };

    static bool heightDataFind(const HeightData &hd, int segmentIndex, float px, float pz, float &result)
    {
        if (hd.segments.empty()) return false;
        if (segmentIndex < 0 || segmentIndex >= (int)hd.segments.size()) return false;
        const std::vector<Vec3> &pts = hd.segments[(size_t)segmentIndex];
        if (pts.size() < 2) return false;
        const float x0 = std::fmin(pts.front().x, pts.back().x), z0 = std::fmin(pts.front().z, pts.back().z);
        const float x1 = std::fmax(pts.front().x, pts.back().x), z1 = std::fmax(pts.front().z, pts.back().z);
        px = px < x0 ? x0 : (px > x1 ? x1 : px);
        pz = pz < z0 ? z0 : (pz > z1 ? z1 : pz);
        const float width = pts.back().x - pts.front().x, height = pts.back().z - pts.front().z;
        const bool useX = std::fabs(width) >= std::fabs(height);
        const bool ascending = useX ? width >= 0 : height >= 0;
        const float pos = useX ? px : pz;
        auto coord = [&](const Vec3 &v) { return useX ? v.x : v.z; };
        const long n = (long)pts.size();
        long cur, prev;
        if (ascending)
        {
            cur = 0;
            prev = 0;
            for (; cur != n && coord(pts[(size_t)cur]) < pos; prev = cur, ++cur) {}
        }
        else
        {   // reverse iteration: rbegin..rend
            cur = n - 1;
            prev = cur;
            for (; cur != -1 && coord(pts[(size_t)cur]) < pos; prev = cur, --cur) {}
        }
        if (cur == (ascending ? 0 : n - 1) || cur == (ascending ? n : -1)) return false;
        const Vec3 &p = pts[(size_t)prev], &c = pts[(size_t)cur];
        const float tt = (pos - coord(p)) / (coord(c) - coord(p));
        result = lerp(p.y, c.y, tt);
        return true;
    }

    bool find(const Affector &a, float px, float pz, float width, FindData &result)
    {
        if (a.points.empty()) return false;
        const float widthSq = sqr(width);
        float distSq = widthSq;
        const int np = (int)a.points.size();
        auto vertexHeight = [&](int i) -> float {
            const HeightData &hd = a.heightData;
            // HeightData::getPoint -> Vector::zero
            if (hd.segments.empty())
            {
                flags |= HF_missingRoadHeights;
                return 0.0f;
            }
            if (i != np - 1)
            {
                if (i >= (int)hd.segments.size() || hd.segments[(size_t)i].empty()) return 0.0f;
                return hd.segments[(size_t)i][0].y;
            }
            const int s = i - 1;
            if (s < 0 || s >= (int)hd.segments.size() || hd.segments[(size_t)s].empty()) return 0.0f;
            return hd.segments[(size_t)s].back().y;
        };
        for (int i = 0; i < np; ++i)
        {
            const float d = sqr(px - a.points[(size_t)i].x) + sqr(pz - a.points[(size_t)i].z);
            if (d < distSq)
            {
                distSq = d;
                result.t = a.lengthTotals[(size_t)i];
                result.height = vertexHeight(i);
            }
        }
        int segmentIndex = 0;
        Vec2 resultPoint;
        bool searchHeight = false;
        for (int i = 0; i < np - 1; ++i)
        {
            const Vec2 s = a.points[(size_t)i], e = a.points[(size_t)i + 1];
            const float tt = ((px - s.x) * (e.x - s.x) + (pz - s.z) * (e.z - s.z)) / (sqr(e.x - s.x) + sqr(e.z - s.z));
            if (tt >= 0 && tt <= 1)
            {
                Vec2 lp;
                lp.x = s.x + (e.x - s.x) * tt;
                lp.z = s.z + (e.z - s.z) * tt;
                const float d = sqr(px - lp.x) + sqr(pz - lp.z);
                if (d < distSq)
                {
                    distSq = d;
                    segmentIndex = i;
                    resultPoint = lp;
                    searchHeight = true;
                    result.t = a.lengthTotals[(size_t)i] + tt * a.lengths[(size_t)i + 1];
                }
            }
        }
        if (distSq < widthSq)
        {
            result.distanceToCenter = std::sqrt(distSq);
            result.length = a.lengthTotals.back();
            if (searchHeight && !heightDataFind(a.heightData, segmentIndex, resultPoint.x, resultPoint.z, result.height))
            {
                flags |= HF_missingRoadHeights;
                result.height = 0.0f;
            }
            return true;
        }
        return false;
    }

    void affect(const Affector &a, float amount)
    {
        if (!(amount > 0.0f)) return;
        const float before = height;
        affectImpl(a, amount);
        if (log)
        {
            char b[256];
            std::snprintf(b, sizeof(b), "%*s%s '%s' amount %.4f: %.4f -> %.4f\n", logDepth * 2 + 2, "", tagToString(a.tag).c_str(), a.hdr.name.c_str(), amount, before, height);
            *log += b;
        }
    }

    void affectImpl(const Affector &a, float amount)
    {
        switch (a.kind)
        {
        case Affector::HeightConstant:
        {
            float nh;
            switch (a.operation)
            {
            case OP_add: nh = height + amount * a.height; break;
            case OP_subtract: nh = height - amount * a.height; break;
            case OP_multiply: nh = lerp(height, height * a.height, amount); break;
            default: nh = amount * a.height + (1.0f - amount) * height; break;
            }
            height = nh;
            break;
        }
        case Affector::HeightFractal:
        {
            auto it = t.fractals_.find(a.familyId);
            if (it == t.fractals_.end())
            {
                flags |= HF_missingFractal;
                break;
            }
            const float fh = a.height * it->second.fractal.getValue(x, z);
            const float old = height;
            switch (a.operation)
            {
            case OP_add: height = old + amount * fh; break;
            case OP_subtract: height = old - amount * fh; break;
            case OP_multiply: height = lerp(old, old * fh, amount); break;
            default: height = lerp(old, fh, amount); break;
            }
            break;
        }
        case Affector::HeightTerrace:
        {
            const float step = a.height;
            if (!(step > 0.0f)) break;
            const float orig = height;
            const float m = std::fmod(orig, step);
            const float low = orig - ((orig < 0) ? (step + m) : m);
            const float mid = low + step * a.fraction;
            const float high = low + step;
            float nh = low;
            if (orig > mid) nh = lerp(low, high, (orig - mid) / (high - mid));
            height = lerp(orig, nh, amount);
            break;
        }
        case Affector::Road:
        {
            if (!a.extent.contains(x, z)) break;
            const float width2 = a.width * 0.5f;
            const float orig = height;
            FindData r;
            if (find(a, x, z, width2, r))
            {
                const float dist = std::fabs(r.distanceToCenter);
                if (dist >= 0.0f && dist <= width2 * (1.0f - a.featherDistance)) height = r.height;
                else height = lerp(r.height, orig, dist / width2);
            }
            break;
        }
        case Affector::River:
        {
            if (!a.extent.contains(x, z)) break;
            const float width2 = a.width * 0.5f;
            const float orig = height;
            FindData r;
            if (find(a, x, z, width2, r))
            {
                const float dist = std::fabs(r.distanceToCenter);
                const float desired = r.height - a.trenchDepth;
                const float subWidth = width2 * a.riverFractal->getValue(r.t);
                const float fe = subWidth * (1.0f - a.featherDistance);
                if (dist <= fe) height = desired;
                else if (dist <= subWidth) height = lerp(desired, orig, sqr(dist / subWidth));
            }
            break;
        }
        default: break;   // shader / color / flora / environment / exclude / passable: no height effect
        }
    }

    void layer(const Layer &L, float prev)
    {
        if (!L.hdr.active || !L.affectsHeight) return;
        const bool onlySubLayers = !L.hasActiveBoundaries && !L.hasActiveFilters && !L.hasActiveAffectors;
        if (onlySubLayers)
        {
            for (auto &c : L.children) layer(*c, prev);
            return;
        }
        float fuzzy = 1.0f;
        if (L.hasActiveBoundaries)
        {
            fuzzy = 0.0f;
            for (const Boundary &b : L.boundaries)
            {
                if (!b.hdr.active) continue;
                const float a = feather(b.featherFunction, b.isWithin(x, z));
                if (a > fuzzy) fuzzy = a;
                if (fuzzy == 1.0f) break;
            }
        }
        if (L.invertBoundaries) fuzzy = 1.0f - fuzzy;
        bool affectSub = false;
        if (fuzzy > 0.0f)
        {
            if (L.hasActiveFilters)
            {
                for (const Filter &f : L.filters)
                {
                    if (!f.hdr.active) continue;
                    const float a = feather(f.featherFunction, filterAmount(f));
                    if (a < fuzzy) fuzzy = a;
                    if (fuzzy == 0.0f) break;
                }
            }
            if (L.invertFilters) fuzzy = 1.0f - fuzzy;
            if (fuzzy > 0.0f)
            {
                affectSub = true;
                if (log)
                {
                    char b[256];
                    std::snprintf(b, sizeof(b), "%*sLAYER '%s' fuzzy %.4f (prev %.4f) height %.4f\n", logDepth * 2, "", L.hdr.name.c_str(), fuzzy, prev, height);
                    *log += b;
                }
                if (L.hasActiveAffectors)
                    for (const Affector &a : L.affectors)
                        if (a.hdr.active && a.affectsHeight()) affect(a, fuzzy * prev);
            }
        }
        if (affectSub && L.hasActiveLayers)
        {
            const float amount = fuzzy * prev;
            ++logDepth;
            for (auto &c : L.children) layer(*c, amount);
            --logDepth;
        }
    }
};

float Terrain::getHeight(float x, float z, uint32_t *flags) const
{
    HeightEval ev(*this, x, z);
    for (auto &l : layers_) ev.layer(*l, 1.0f);
    if (flags) *flags = ev.flags;
    return ev.height;
}

float Terrain::getHeightMesh(float x, float z, uint32_t *flags) const
{
    // The renderer/collision surface: each tile (tileWidth = chunkWidth / tilesPerChunk, aligned to multiples of tileWidth)
    // is a fan of 8 triangles around its centre pole over a 3x3 grid of poles spaced tileWidth/2 (ServerChunk::createIndexList
    // + constructionTriangleIndirectionArray; ServerChunk::getHeightAt intersects a vertical ray with those planes).
    const float tile = (header_.tilesPerChunk > 0 && header_.chunkWidth > 0) ? header_.chunkWidth / (float)header_.tilesPerChunk : 4.0f;
    const float half = tile * 0.5f;
    const float tx = std::floor(x / tile) * tile, tz = std::floor(z / tile) * tile;
    uint32_t fl = 0;
    float p[3][3];
    for (int j = 0; j < 3; ++j)
        for (int i = 0; i < 3; ++i)
        {
            uint32_t f = 0;
            p[i][j] = getHeight(tx + (float)i * half, tz + (float)j * half, &f);
            fl |= f;
        }
    if (flags) *flags = fl;
    // construction order (x,z offsets): centre (1,1) with consecutive ring vertices
    static const int tri[8][4] = {{0, 2, 1, 2}, {1, 2, 2, 2}, {2, 2, 2, 1}, {2, 1, 2, 0}, {2, 0, 1, 0}, {1, 0, 0, 0}, {0, 0, 0, 1}, {0, 1, 0, 2}};
    const float u = (x - tx) / half, v = (z - tz) / half;     // 0..2
    float best = p[1][1];
    float bestMiss = 1e30f;
    for (int k = 0; k < 8; ++k)
    {
        const float ax = (float)tri[k][0] - 1.0f, az = (float)tri[k][1] - 1.0f, bx = (float)tri[k][2] - 1.0f, bz = (float)tri[k][3] - 1.0f;
        // barycentric of (u-1, v-1) in triangle (0,0),(a),(b)
        const float px = u - 1.0f, pz = v - 1.0f;
        const float det = ax * bz - az * bx;
        const float wa = (px * bz - pz * bx) / det, wb = (ax * pz - az * px) / det;
        const float wc = 1.0f - wa - wb;
        const float miss = std::fmax(std::fmax(-wa, -wb), -wc);
        if (miss < bestMiss)
        {
            bestMiss = miss;
            best = wc * p[1][1] + wa * p[tri[k][0]][tri[k][1]] + wb * p[tri[k][2]][tri[k][3]];
        }
    }
    return best;
}

std::string Terrain::traceHeight(float x, float z) const
{
    std::string log;
    HeightEval ev(*this, x, z);
    ev.log = &log;
    for (auto &l : layers_) ev.layer(*l, 1.0f);
    char b[128];
    std::snprintf(b, sizeof(b), "RESULT %.6f flags 0x%x\n", ev.height, ev.flags);
    log += b;
    return log;
}

bool Terrain::getWaterHeight(float x, float z, float &height) const
{
    // Local water tables: rectangle/polygon boundaries flagged localWaterTable, in layer-tree order; then the global table.
    struct Walk
    {
        static bool run(const Layer &l, float x, float z, float &h)
        {
            if (!l.hdr.active) return false;
            for (const Boundary &b : l.boundaries)
                if (b.hdr.active && b.localWaterTable && (b.kind == Boundary::Rectangle || b.kind == Boundary::Polygon) && b.isWithin(x, z) > 0.0f)
                {
                    h = b.waterHeight;
                    return true;
                }
            for (auto &c : l.children) if (run(*c, x, z, h)) return true;
            return false;
        }
    };
    for (auto &l : layers_) if (Walk::run(*l, x, z, height)) return true;
    if (header_.useGlobalWaterTable)
    {
        height = header_.globalWaterTableHeight;
        return true;
    }
    return false;
}

Terrain::Stats Terrain::stats() const
{
    Stats st;
    struct Walk
    {
        static void run(const Layer &l, Stats &s)
        {
            ++s.layers;
            if (l.affectsHeight) ++s.heightLayers;
            s.boundaries += (int)l.boundaries.size();
            s.filters += (int)l.filters.size();
            s.affectors += (int)l.affectors.size();
            for (auto &b : l.boundaries) s.byTag[tagToString(b.tag)]++;
            for (auto &f : l.filters) s.byTag[tagToString(f.tag)]++;
            for (auto &a : l.affectors) s.byTag[tagToString(a.tag)]++;
            for (auto &c : l.children) run(*c, s);
        }
    };
    for (auto &l : layers_) Walk::run(*l, st);
    return st;
}

}} // namespace swg::terrain
