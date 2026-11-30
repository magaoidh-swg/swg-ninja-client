// ChunkGenerator.cpp -- TerrainGenerator::generateChunk and the per-pole layer pipeline
#include "ChunkGenerator.h"
#include "X87.h"
#include "X87Precision.h"   // X87::shadow::noteControlWordChanged
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT


namespace swg { namespace terrain {

// ======================================================================================================================================
// TGA image (the original Image class as the terrain code uses it)
// ======================================================================================================================================
// TargaFormat::loadImage from a buffer with its three decoders, type 1, type 2 and type 3
//   * refused: fewer than 18 bytes, an origin other than lower left (descriptor & 0x30), a non-zero x / y origin, every other image type
//     (0, 9, 10, 11, 0x20, 0x21 and the rest: RLE and unknown types are not supported);
//   * type 1: 8 bit indices into a 256 entry, 24 bit colour map starting at 0; the image keeps the FIRST byte of each map entry (blue), 8 bit;
//   * type 2: 24 bit with no alpha bits or 32 bit with 8 alpha bits (descriptor & 0xf); a colour map, if there is one, is skipped;
//     masks / 0xff00 / 0xff (0xff000000)
//   * type 3: 8 bit, no colour map;
//   * every decoder copies the file's rows in REVERSE order: the last row of the file (the top of a lower-left origin picture) becomes
//     memory row 0.
// The original reads past the end of a truncated buffer; here a truncated file is refused instead (a deviation that only affects broken files).
bool TerrainImage::loadTga(const std::vector<uint8_t> &file, TerrainImage &out, std::string *error)
{
    auto fail = [&](const char *m) {
        if (error) *error = m;
        return false;
    };
    if (file.size() < 18) return fail("buffer cannot be a targa, smaller than the header");
    const int idLen = file[0], cmapType = file[1], type = file[2];
    const int cmapStart = file[3] | (file[4] << 8), cmapLen = file[5] | (file[6] << 8), cmapBits = file[7];
    const int xOrigin = file[8] | (file[9] << 8), yOrigin = file[10] | (file[11] << 8);
    const int w = file[12] | (file[13] << 8), h = file[14] | (file[15] << 8), bpp = file[16], descriptor = file[17];
    if (descriptor & 0x30) return fail("TargaFormat only supports lower left origin");
    if (xOrigin != 0 || yOrigin != 0) return fail("TargaFormat does not support non-zero origins");
    size_t offset = 18 + static_cast<size_t>(idLen);
    const uint8_t *palette = nullptr;
    if (type == 1)
    {
        if (bpp != 8) return fail("Targa type 1 does not support this bit depth");
        if (cmapType != 1 || cmapStart != 0 || cmapLen != 256 || cmapBits != 24) return fail("Targa type 1 needs a 256 entry, 24 bit colour map starting at 0");
        if (file.size() < offset + 768) return fail("truncated TGA");
        palette = file.data() + offset;
        offset += 768;
    }
    else if (type == 2)
    {
        const int alphaBits = descriptor & 0xf;
        if (bpp != 24 && bpp != 32) return fail("Targa type 2 does not support this bit depth");
        if (bpp == 32 ? alphaBits != 8 : alphaBits != 0) return fail("TargaFormat does not support these alpha bits");
        if (cmapType != 0) offset += static_cast<size_t>(cmapLen) * static_cast<size_t>((cmapBits + 7) >> 3);
    }
    else if (type == 3)
    {
        if (bpp != 8) return fail("Targa type 3 does not support this bit depth");
        if (cmapType != 0 || cmapLen != 0) return fail("Targa type 3 must have no colour map");
    }
    else
        return fail("TargaFormat does not support this image type");
    const int bytesPerPixel = (bpp + 7) >> 3;
    const size_t pitch = static_cast<size_t>(w) * static_cast<size_t>(bytesPerPixel);
    const size_t bytes = pitch * static_cast<size_t>(h);
    if (w <= 0 || h <= 0 || file.size() < offset + bytes) return fail("truncated TGA");
    out.width = w;
    out.height = h;
    out.bytesPerPixel = bytesPerPixel;
    out.pitch = static_cast<int>(pitch);
    out.format = bpp == 8 ? 6 : (bpp == 24 ? 1 : 0);                        // Image::getPixelFormat of the masks set above
    out.data.resize(bytes);
    for (int row = 0; row < h; ++row)
    {
        const uint8_t *source = file.data() + offset + static_cast<size_t>(h - 1 - row) * pitch;
        uint8_t *target = out.data.data() + static_cast<size_t>(row) * pitch;
        if (palette)
            for (int x = 0; x < w; ++x) target[x] = palette[static_cast<size_t>(source[x]) * 3];
        else
            std::memcpy(target, source, pitch);
    }
    return true;
}

// getPixel(out, image, x, y): out-of-range -> the default colour (black); format 1 (BGR memory order) swaps r/b.
PackedRgb TerrainImage::getPixel(int x, int y) const
{
    PackedRgb c = {0, 0, 0};
    if (x < 0 || x >= width || y < 0 || y >= height) return c;
    const uint8_t *p = data.data() + static_cast<size_t>(pitch) * y + static_cast<size_t>(bytesPerPixel) * x;
    if (format == 1)
    {
        c.r = p[2];
        c.g = p[1];
        c.b = p[0];
    }
    else
    {
        c.r = p[0];
        c.g = p[1];
        c.b = p[2];
    }
    return c;
}

// ======================================================================================================================================
// runtime tree (what TerrainGenerator::load / prepare derive from the file)
// ======================================================================================================================================
namespace {

struct RtBoundary
{
    const Boundary *b = nullptr;
    float x0 = 0, z0 = 0, x1 = 0, z1 = 0;           // rectangle (normalised)
    float ix0 = 0, iz0 = 0, ix1 = 0, iz1 = 0;       // rectangle inner bounds
    float r2 = 0;                                   // circle radius squared (+0x28)
    float ex0 = 0, ez0 = 0, ex1 = 0, ez1 = 0;       // polygon / polyline extent
};

struct RtFilter
{
    const Filter *f = nullptr;
    float lowCos = 0, highCos = 0;                  // FilterSlope +0x24 / +0x28 (cosines); FilterDirection +0x24 / +0x28 (angle / 2pi)
};

struct RtAffector
{
    const Affector *a = nullptr;
    std::vector<float> lengths, totals;             // AffectorBoundaryPoly::recalculate: segment lengths and running totals (floats)
    float ext[4] = {0, 0, 0, 0};                    // +0x44 minX, +0x48 minZ, +0x4c maxX, +0x50 maxZ (polyline extent grown by the width)
    std::shared_ptr<MultiFractal> river;            // AffectorRiver +0x6c width modulation fractal (1D)
};

struct RtLayer
{
    const Layer *l = nullptr;
    std::vector<RtBoundary> boundaries;
    std::vector<RtFilter> filters;
    std::vector<RtAffector> affectors;
    std::vector<RtLayer> sub;
    int activeBoundaryCount = 0, activeFilterCount = 0, activeAffectorCount = 0, activeSublayerCount = 0;             // active counts (+0x40 .. +0x4c, Layer::prepare)
    bool invertBoundaries = false, invertFilters = false;
    bool hasExtent = false;                         // +0x52
    float ext[4] = {FLT_MAX, FLT_MAX, -FLT_MAX, -FLT_MAX};   // +0x54 minX, +0x58 minZ, +0x5c maxX, +0x60 maxZ
};

struct FractalCacheEntry
{
    bool valid = false;
    float x = 0, z = 0, value = 0;
};
struct FractalCache
{
    int dim = 0;
    std::vector<FractalCacheEntry> e;
};

const float kHalfPi = 3.1415927410125732f * 0.5f;                  // static = pi * 0.5 (float)
const float kInvTwoPi = 1.0f / (3.1415927410125732f * 2.0f);        // static = 1 / (2 pi) (float)
const float kRandomToUnit = 4.656612873077393e-10f;                 // 1 / 2^31 (float): takes the random generator's integer to [0, 1)
const float kByteToUnit = 0.003921568859368563f;                    // 1 / 255 (float)

} // namespace

struct ChunkGenerator::Impl
{
    const Terrain &t;
    FpPrecision prec;
    TerrainFileReader reader;
    std::vector<RtLayer> top;
    std::map<std::string, TerrainImage> images;       // by affector image name
    std::vector<std::string> missing, unimpl;
    std::map<int, MultiFractal> fractals;               // the file's fractal families with the noise tables rebuilt at this precision
    mutable std::map<int, FractalCache> caches;
    mutable bool groupsPrepared = false;
    mutable std::vector<float> ones;
    // TerrainGenerator +0x4c .. +0x50 beyond the file's layers (`top`): the layers ChunkGenerator::addLayer appended.  `rt` is made by prepare(); until then its counts are zero.  The
    // extent of a layer is read from the live Layer object (the notification calculates it on the layer, not on the generator) before every generation.
    struct RuntimeLayer
    {
        Layer *layer = nullptr;
        RtLayer rt;
    };
    mutable std::vector<RuntimeLayer> runtime;
    mutable const Layer *debugLayer = nullptr;       // diagnostics: for this layer only the first debugAffLimit affectors / debugChildLimit children run (-1 = all)
    mutable int debugAffLimit = -1, debugChildLimit = -1;
    mutable int debugTopLimit = -1;                   // diagnostics: only the first N active top-level layers run (-1 = all)

    Impl(const Terrain &terrain, FpPrecision p, TerrainFileReader r) : t(terrain), prec(p), reader(std::move(r)) {}

    // FractalGroup::setCacheDimensions(w, h) -> MultiFractal::setCacheDimensions: for every family, (re)allocate and zero the
    // (w x h) cache only when the current one is smaller. generateChunk calls it once, with its own pole count, when the
    // generator's "prepared" flag (+0x60) is still clear; the appearance constructor calls it with (pad + tilesPerChunk) * 2.
    void setCacheDimensions(int w) const
    {
        groupsPrepared = true;
        for (const auto &kv : fractals)
        {
            FractalCache &fc = caches[kv.first];
            if (fc.dim < w)
            {
                fc.dim = w;
                fc.e.assign(static_cast<size_t>(w) * w, FractalCacheEntry());
            }
        }
    }

    void note(std::vector<std::string> &v, const std::string &s) { if (std::find(v.begin(), v.end(), s) == v.end()) v.push_back(s); }

    const TerrainImage *image(const std::string &name) const
    {
        auto it = images.find(name);
        return it == images.end() || it->second.width == 0 ? nullptr : &it->second;
    }
    void loadImage(const std::string &name, bool bitmapFamily = false)
    {
        if (name.empty() || images.count(name)) return;
        TerrainImage img;
        std::vector<uint8_t> bytes;
        if (reader && reader(name, bytes) && TerrainImage::loadTga(bytes, img))
        {
            // a bitmap family's image: Image::load, then the image is deleted again unless its pixel format is 6
            // (8 bit); the family then has no image.  The file was read, so it is not "missing" (the original gives no message either).
            if (bitmapFamily && img.format != 6) img = TerrainImage();
            images[name] = img;
        }
        else
        {
            images[name] = TerrainImage();
            note(missing, name);
        }
    }

    // ---- boundary derived data ---------------------------------------------------------------------------------------------------
    void prepareBoundary(RtBoundary &r) const
    {
        const Boundary &b = *r.b;
        if (b.kind == Boundary::Circle)
            r.r2 = b.radius * b.radius;                                              // stored as float
        else if (b.kind == Boundary::Rectangle)
        {
            r.x0 = b.rect.x0;
            r.z0 = b.rect.z0;
            r.x1 = b.rect.x1;
            r.z1 = b.rect.z1;
            if (r.x1 < r.x0) std::swap(r.x0, r.x1);
            if (r.z1 < r.z0) std::swap(r.z0, r.z1);
            const float w = r.x1 - r.x0, h = r.z1 - r.z0;
            const float m = (w <= h) ? w : h;
            // `fld feather; fmul m; fmul 0.5` stays in the register and is added to / subtracted from each stored bound
            // the product is exact in a double, so PC_53 rounds only the sums; PC_24 rounds the inset to 24 bits first.
            const double feD = static_cast<double>(b.featherDistance) * static_cast<double>(m) * 0.5;
            if (prec == FpPrecision::PC24)
            {
                const float fe = static_cast<float>(feD);
                r.ix0 = r.x0 + fe;
                r.iz0 = r.z0 + fe;
                r.ix1 = r.x1 - fe;
                r.iz1 = r.z1 - fe;
            }
            else
            {
                r.ix0 = static_cast<float>(static_cast<double>(r.x0) + feD);
                r.iz0 = static_cast<float>(static_cast<double>(r.z0) + feD);
                r.ix1 = static_cast<float>(static_cast<double>(r.x1) - feD);
                r.iz1 = static_cast<float>(static_cast<double>(r.z1) - feD);
            }
        }
        else
        {   // polygon / polyline (+ width)
            r.ex0 = r.ez0 = FLT_MAX;
            r.ex1 = r.ez1 = -FLT_MAX;
            for (const Vec2 &p : b.points)
            {
                if (p.x < r.ex0) r.ex0 = p.x;
                if (p.z < r.ez0) r.ez0 = p.z;
                if (r.ex1 < p.x) r.ex1 = p.x;
                if (r.ez1 < p.z) r.ez1 = p.z;
            }
            if (b.kind == Boundary::Polyline)
            {
                r.ex0 -= b.width;
                r.ex1 += b.width;
                r.ez0 -= b.width;
                r.ez1 += b.width;
            }
        }
    }

    // AffectorBoundaryPoly::recalculate (the AffectorRiver constructor's fractal: scale 0.01, gain 0.9, 3 octaves)
    void prepareRoad(RtAffector &ra) const
    {
        const Affector &a = *ra.a;
        ra.ext[0] = ra.ext[1] = FLT_MAX;
        ra.ext[2] = ra.ext[3] = -FLT_MAX;
        for (const Vec2 &p : a.points) expandPoint(ra.ext, p.x, p.z);
        ra.ext[0] = ra.ext[0] - a.width;
        ra.ext[1] = ra.ext[1] - a.width;
        ra.ext[2] = a.width + ra.ext[2];
        ra.ext[3] = a.width + ra.ext[3];
        ra.lengths.assign(1, 0.0f);
        ra.totals.assign(1, 0.0f);
        for (size_t k = 1; k < a.points.size(); ++k)
        {
            // dx / dz, the sum of squares and fsqrt all stay in the register; only the length is stored
            float len;
            if (prec == FpPrecision::PC24)
            {
                const float dx = a.points[k].x - a.points[k - 1].x, dz = a.points[k].z - a.points[k - 1].z;
                len = std::sqrt(dz * dz + dx * dx);
            }
            else
            {
                const double dx = static_cast<double>(a.points[k].x) - a.points[k - 1].x, dz = static_cast<double>(a.points[k].z) - a.points[k - 1].z;
                len = static_cast<float>(std::sqrt(dz * dz + dx * dx));
            }
            ra.lengths.push_back(len);
            ra.totals.push_back(ra.totals[k - 1] + len);
        }
        if (a.kind == Affector::River)
        {
            ra.river = std::make_shared<MultiFractal>();
            ra.river->setScale(0.01f, 0.01f);
            ra.river->setGain(true, 0.9f);
            ra.river->setNumberOfOctaves(3);
            if (prec == FpPrecision::PC24) ra.river->setSeedOriginal<float>(ra.river->seed());
            else ra.river->setSeedOriginal<double>(ra.river->seed());
        }
    }

    // expand: grow ext (minX, minZ, maxX, maxZ) by the boundary's extent
    static void expandPoint(float *e, float x, float z)
    {
        if (x < e[0]) e[0] = x;
        if (z < e[1]) e[1] = z;
        if (e[2] < x) e[2] = x;
        if (e[3] < z) e[3] = z;
    }
    static void expand(const RtBoundary &r, float *e)
    {
        const Boundary &b = *r.b;
        switch (b.kind)
        {
        case Boundary::Circle:
            expandPoint(e, b.cx - b.radius, b.cz - b.radius);
            expandPoint(e, b.cx + b.radius, b.cz + b.radius);
            break;
        case Boundary::Rectangle:
            expandPoint(e, r.x0, r.z0);
            expandPoint(e, r.x1, r.z1);
            break;
        default:
            expandPoint(e, r.ex0, r.ez0);
            expandPoint(e, r.ex1, r.ez1);
            break;
        }
    }

    // `fld pi; fmul deg; fmul 1/180` (both constants are floats): every product rounds at the register precision,
    // the result is stored as a float argument
    float toRadians(float deg) const
    {
        const float pi = 3.1415927410125732f, k = 0.0055555556900799274f;
        if (prec == FpPrecision::PC24)
        {
            const float p = pi * deg;
            return p * k;
        }
        return static_cast<float>(static_cast<double>(pi) * static_cast<double>(deg) * static_cast<double>(k));
    }

    // tree construction (TerrainGenerator::load -> Layer::load, then prepare)
    RtLayer buildLayer(const Layer &L)
    {
        RtLayer r;
        r.l = &L;
        r.invertBoundaries = L.invertBoundaries;
        r.invertFilters = L.invertFilters;
        for (const Boundary &b : L.boundaries)
        {
            RtBoundary rb;
            rb.b = &b;
            prepareBoundary(rb);
            r.boundaries.push_back(rb);
        }
        for (const Filter &f : L.filters)
        {
            RtFilter rf;
            rf.f = &f;
            if (f.kind == Filter::Slope)
            {   // angles are read in degrees, converted `deg * pi * (1/180)`; the setters clamp to [0, pi/2] and
                // store fsin(pi/2 - a) (the subtraction rounds at the register precision): +0x28 = cos(first), +0x24 = cos(second)
                auto cosOf = [this](float deg) -> float {
                    float a = toRadians(deg);
                    if (a < 0.0f) a = 0.0f;
                    else if (a > kHalfPi) a = kHalfPi;
                    const double arg = prec == FpPrecision::PC24 ? static_cast<double>(kHalfPi - a) : static_cast<double>(kHalfPi) - static_cast<double>(a);
                    return x87::fsinFloat(arg);
                };
                rf.highCos = cosOf(f.low);      // first value read
                rf.lowCos = cosOf(f.high);      // second value read
            }
            else if (f.kind == Filter::Direction)
            {   // first -> clamp >= -pi, +0x28 = a * (1/2pi); second -> clamp <= pi, +0x24 = a * (1/2pi)
                const float pi = 3.1415927410125732f;
                float a1 = toRadians(f.low);
                float a2 = toRadians(f.high);
                if (a1 < -pi) a1 = -pi;
                if (a2 > pi) a2 = pi;
                rf.lowCos = static_cast<float>(static_cast<double>(a1) * static_cast<double>(kInvTwoPi));    // +0x28
                rf.highCos = static_cast<float>(static_cast<double>(a2) * static_cast<double>(kInvTwoPi));   // +0x24
            }
            r.filters.push_back(rf);
        }
        for (const Affector &a : L.affectors)
        {
            RtAffector ra;
            ra.a = &a;
            if (a.kind == Affector::Road || a.kind == Affector::River) prepareRoad(ra);
            r.affectors.push_back(ra);
        }
        for (const auto &c : L.children) r.sub.push_back(buildLayer(*c));
        // Layer::prepare: active counts
        for (const RtBoundary &b : r.boundaries) if (b.b->hdr.active) ++r.activeBoundaryCount;
        for (const RtFilter &f : r.filters) if (f.f->hdr.active) ++r.activeFilterCount;
        for (const RtAffector &a : r.affectors) if (a.a->hdr.active) ++r.activeAffectorCount;
        for (const RtLayer &c : r.sub) if (c.l->hdr.active) ++r.activeSublayerCount;
        return r;
    }
    // Layer::calculateExtent (recursion over active sublayers)
    static void calculateExtent(RtLayer &r)
    {
        r.hasExtent = false;
        if (!r.invertBoundaries)
        {
            r.ext[0] = r.ext[1] = FLT_MAX;
            r.ext[2] = r.ext[3] = -FLT_MAX;
            for (const RtBoundary &b : r.boundaries)
                if (b.b->hdr.active)
                {
                    r.hasExtent = true;
                    expand(b, r.ext);
                }
            for (RtLayer &c : r.sub)
                if (c.l->hdr.active) calculateExtent(c);
        }
    }

    // the extent fields of a run time layer's runtime tree follow the layer object (Layer +0x52 .. +0x60)
    static void copyExtents(RtLayer &r, const Layer &l)
    {
        r.hasExtent = l.useExtent;
        r.ext[0] = l.extent.x0;
        r.ext[1] = l.extent.z0;
        r.ext[2] = l.extent.x1;
        r.ext[3] = l.extent.z1;
        for (size_t i = 0; i < r.sub.size() && i < l.children.size(); ++i)
            copyExtents(r.sub[i], *l.children[i]);
    }
    void syncRuntimeExtents() const
    {
        for (RuntimeLayer &rl : runtime)
            copyExtents(rl.rt, *rl.layer);
    }

    void init()
    {
        for (const auto &kv : t.fractals())
        {
            MultiFractal mf = kv.second.fractal;
            if (prec == FpPrecision::PC24) mf.setSeedOriginal<float>(mf.seed());
            else mf.setSeedOriginal<double>(mf.seed());
            fractals.emplace(kv.first, mf);
        }
        for (const auto &l : t.layers()) top.push_back(buildLayer(*l));
        for (RtLayer &l : top) if (l.l->hdr.active) calculateExtent(l);
        // assets used by active affectors / filters
        // The original loads a ramp affector's image in AffectorColorRampHeight/Fractal::load and every bitmap family's image in
        // BitmapGroup::load, i.e. for the whole file whether or not the layer is active; a missing file makes the original fail.
        struct Walk
        {
            static void run(Impl &impl, const RtLayer &l)
            {
                for (const RtAffector &a : l.affectors)
                    if (a.a->kind == Affector::ColorRampHeight || a.a->kind == Affector::ColorRampFractal) impl.loadImage(a.a->image);
                for (const RtLayer &c : l.sub) run(impl, c);
            }
        };
        for (const BitmapFamily &bf : t.bitmaps()) loadImage(bf.file, true);
        for (const RtLayer &l : top) Walk::run(*this, l);
    }
};

// ======================================================================================================================================
// x87 precision control guard
// ======================================================================================================================================
namespace {
struct PrecisionGuard
{
#if defined(_MSC_VER) && defined(_M_X64)
    // x64 only: the same selection and restore of the precision control on the thread's software x87 word, which the x87 routines of
    // X87.h compute under (X87::PrecisionScope gives the words _controlfp_s gives on x86: tests/x87Precision)
    ::X87::PrecisionScope scope;
    explicit PrecisionGuard(FpPrecision p) : scope(p == FpPrecision::PC24 ? 24 : 53) {}
#else
    explicit PrecisionGuard(FpPrecision) {}
#endif
};
} // namespace

// ======================================================================================================================================
// the generator, instantiated per x87 register precision X
// ======================================================================================================================================
namespace {

template <class X> struct Gen
{
    const ChunkGenerator::Impl &impl;
    GeneratorChunkData &chunkData;
    const int n;

    Gen(const ChunkGenerator::Impl &i, GeneratorChunkData &c) : impl(i), chunkData(c), n(c.numberOfPoles) {}

    static X C(float v) { return static_cast<X>(v); }
    static X C(double v) { return static_cast<X>(v); }
    static X C(int v) { return static_cast<X>(v); }

    // ---- random --------------------------------------------------------------------------------------------------------------------
    // `fild random; fmul 4.656613e-10f; fstp float`: exact integer load, one rounding in the register, one in the store
    // RandomGenerator::randomNumber (ran1) on the chunk data's embedded generator, with the table index `iy / 6669205.0f` divided and
    // truncated at the register precision X (fild; fdiv; __ftol): under PC_24 the quotient rounds to 24 bits before the truncation, which the
    // shared RandomGenerator::random() (double quotient) does not model. The state layout is the generator's own (idnum, iy, iv[322]).
    struct Ran1State { int32_t idnum, iy, iv[322]; };
    SWG_PORTABLE_LAYOUT(sizeof(Ran1State) == sizeof(RandomGenerator), "RandomGenerator layout");
    int ran1()
    {
        Ran1State &st = *reinterpret_cast<Ran1State *>(&chunkData.legacyRandomGenerator);
        auto schrage = [](int32_t idnum) -> int32_t {
            const int32_t k = idnum / RandomGenerator::IQ;
            int32_t v = RandomGenerator::IA * (idnum - k * RandomGenerator::IQ) - RandomGenerator::IR * k;
            if (v < 0) v += RandomGenerator::IM;
            return v;
        };
        if (st.idnum <= 0 || st.iy == 0)
        {
            st.idnum = (-st.idnum < 1) ? 1 : -st.idnum;
            for (int j = RandomGenerator::NTAB + 7; j >= 0; --j)
            {
                st.idnum = schrage(st.idnum);
                if (j < RandomGenerator::NTAB) st.iv[j] = st.idnum;
            }
            st.iy = st.iv[0];
        }
        st.idnum = schrage(st.idnum);
        const int j = static_cast<int>(static_cast<X>(static_cast<double>(st.iy) / static_cast<double>(RandomGenerator::NDIV)));
        st.iy = st.iv[j];
        st.iv[j] = st.idnum;
        return st.iy;
    }
    // `fild r; fmul k`: the integer is loaded exactly into the register (no rounding even at PC_24), only the product rounds to the register precision
    static X mulInt(int r, float k) { return static_cast<X>(static_cast<double>(r) * static_cast<double>(k)); }
    float randomReal01()
    {
        return static_cast<float>(mulInt(ran1(), kRandomToUnit));
    }

    // ---- ShaderInfo ----------------------------------------------------------------------------------------------------------------
    static float getChildChoice(const ShaderInfo &s) { return static_cast<float>(C(static_cast<int>(s.childChoice)) * C(kByteToUnit)); }
    static void setChildChoice(ShaderInfo &s, float v) { s.childChoice = static_cast<uint8_t>(static_cast<int>(C(v) * C(255.0f))); }

    int findFamilyIndex(int id) const
    {
        const std::vector<ShaderFamily> &f = impl.t.shaders();
        for (size_t i = 0; i < f.size(); ++i) if (f[i].id == id) return static_cast<int>(i);
        return -1;
    }
    // ShaderGroup::chooseShader
    ShaderInfo chooseShader(int familyId) const
    {
        ShaderInfo s = {0, 0, 0};
        const int idx = findFamilyIndex(familyId);
        if (idx != -1 && !impl.t.shaders()[static_cast<size_t>(idx)].children.empty())
        {
            s.priority = static_cast<uint8_t>(idx);
            s.familyId = static_cast<uint8_t>(familyId);
        }
        return s;
    }
    // ShaderGroup::getFamilyFeatherClamp
    float familyFeatherClamp(int familyId) const
    {
        const int idx = findFamilyIndex(familyId);
        return idx == -1 ? 0.0f : impl.t.shaders()[static_cast<size_t>(idx)].featherClamp;
    }

    // fractal cache -
    const MultiFractal *fractal(int family) const
    {
        auto it = impl.fractals.find(family);
        return it == impl.fractals.end() ? nullptr : &it->second;
    }
    X fractalValue(int family, float wx, float wz, int x, int z) const
    {
        const MultiFractal *mf = fractal(family);
        if (!mf) return C(0.0f);
        FractalCache &fc = impl.caches[family];
        // the original would index out of bounds (never reached with a prepared cache)
        if (fc.dim < n)
        {
            fc.dim = n;
            fc.e.assign(static_cast<size_t>(n) * n, FractalCacheEntry());
        }
        FractalCacheEntry &e = fc.e[static_cast<size_t>(z) * fc.dim + x];
        const float eps = 9.999999747378752e-06f;
        if (e.valid && static_cast<float>(C(e.x) - C(eps)) <= wx && wx <= static_cast<float>(C(e.x) + C(eps)) &&
            static_cast<float>(C(e.z) - C(eps)) <= wz && wz <= static_cast<float>(C(e.z) + C(eps)))
            return C(e.value);
        e.valid = true;
        e.x = wx;
        e.z = wz;
        float stored = 0;
        const X v = mf->valueOriginal<X>(wx, wz, &stored);
        e.value = stored;
        return v;
    }

    // feather functions (the inline switch) -
    static X featherFn(int fn, X v)
    {
        switch (fn)
        {
        case 0: return v;
        case 1: return v * v;
        case 2: return static_cast<X>(std::sqrt(v));
        case 3: return (C(3.0f) - (v + v)) * v * v;
        default: return C(0.0f);
        }
    }

    // ---- boundaries ----------------------------------------------------------------------------------------------------------------
    X circleWithin(const RtBoundary &r, float wx, float wz) const
    {
        const Boundary &b = *r.b;
        const X dx = C(b.cx) - C(wx);                       // fld cx; fsub x: stays in the register (only the sum of squares is stored as a float)
        const X dz = C(b.cz) - C(wz);
        const float d2 = static_cast<float>(dz * dz + dx * dx);
        if (r.r2 < d2) return C(0.0f);
        X inner = (C(1.0f) - C(b.featherDistance)) * C(b.radius);
        inner = inner * inner;
        if (C(d2) <= inner) return C(1.0f);
        return C(1.0f) - (C(d2) - inner) / (C(r.r2) - inner);
    }
    // A rectangle of the file is axis aligned; the +0x3c rotation flag is set only by the terrain modification helper (setCenter / setRotation of an object's layer): the
    // point is taken into the rectangle's own frame first, stored as floats, and then compared with the rectangle.
    X rectWithin(const RtBoundary &r, float wx, float wz) const
    {
        const Boundary &b = *r.b;
        if (b.rotated)
        {
            const Transform2d &t = b.xform;
            const X dx = C(wx) - C(t.tx);                                                  // fld x; fsub tx
            const X dy = C(wz) - C(t.ty);                                                  // fld z; fsub ty
            const float dyStored = static_cast<float>(dy);                                 // fst dword [ebp+0xc]: the second product uses the rounded copy
            const float localZ = static_cast<float>(dy * C(t.m11) + dx * C(t.m01));
            const float localX = static_cast<float>(dx * C(t.m00) + C(dyStored) * C(t.m10));
            wx = localX;
            wz = localZ;
        }
        if (wx < r.x0 || wx > r.x1 || wz < r.z0 || wz > r.z1) return C(0.0f);
        if (b.featherDistance == 0.0f) return C(1.0f);
        if (!(wx < r.ix0 || wx > r.ix1 || wz < r.iz0 || wz > r.iz1)) return C(1.0f);
        const float left = wx - r.x0, right = r.x1 - wx, top = wz - r.z0, bottom = r.z1 - wz;
        const float w = r.x1 - r.x0, h = r.z1 - r.z0;
        const float m = (w <= h) ? w : h;
        const X fe = C(b.featherDistance) * C(m) * C(0.5f);
        X d = fe;
        if (C(left) < d) d = C(left);
        if (C(right) < d) d = C(right);
        if (C(top) < d) d = C(top);
        if (C(bottom) < d) d = C(bottom);
        return d / fe;
    }
    X polygonWithin(const RtBoundary &r, float wx, float wz) const
    {
        const Boundary &b = *r.b;
        if (wx < r.ex0 || wx > r.ex1 || wz < r.ez0 || wz > r.ez1) return C(0.0f);
        const std::vector<Vec2> &p = b.points;
        const int cnt = static_cast<int>(p.size());
        if (cnt <= 0) return C(0.0f);
        bool in = false;
        for (int i = 0, j = cnt - 1; i < cnt; j = i++)
        {
            const float xi = p[static_cast<size_t>(i)].x, zi = p[static_cast<size_t>(i)].z, xj = p[static_cast<size_t>(j)].x, zj = p[static_cast<size_t>(j)].z;
            if (((zi <= wz && wz < zj) || (zj <= wz && wz < zi)) &&
                C(wx) < ((C(xj) - C(xi)) * (C(wz) - C(zi))) / (C(zj) - C(zi)) + C(xi))
                in = !in;
        }
        if (!in) return C(0.0f);
        if (b.featherDistance == 0.0f) return C(1.0f);
        X best = C(b.featherDistance) * C(b.featherDistance);
        const float limit = static_cast<float>(best);
        for (int i = 0; i < cnt; ++i)
        {
            const X d = (C(wx) - C(p[static_cast<size_t>(i)].x)) * (C(wx) - C(p[static_cast<size_t>(i)].x)) +
                        (C(wz) - C(p[static_cast<size_t>(i)].z)) * (C(wz) - C(p[static_cast<size_t>(i)].z));
            if (d < best) best = C(static_cast<float>(d));
        }
        for (int i = 0; i < cnt; ++i)
        {
            const int j = (i + cnt - 1) % cnt;       // the previous point: starts at the last point, then follows i
            const float xj = p[static_cast<size_t>(j)].x, zj = p[static_cast<size_t>(j)].z;
            const float dxe = static_cast<float>(C(xj) - C(p[static_cast<size_t>(i)].x));
            const float dze = static_cast<float>(C(zj) - C(p[static_cast<size_t>(i)].z));
            const float ex = p[static_cast<size_t>(i)].x - xj;
            const float ez = p[static_cast<size_t>(i)].z - zj;
            const float u = static_cast<float>(((C(wz) - C(zj)) * C(ez) + (C(wx) - C(xj)) * C(ex)) / (C(dxe) * C(dxe) + C(dze) * C(dze)));
            if (0.0f <= u && u <= 1.0f)
            {
                const X px = C(wx) - (C(ex) * C(u) + C(xj));
                const X pz = C(wz) - (C(ez) * C(u) + C(zj));
                const X d = px * px + pz * pz;
                if (d < best) best = C(static_cast<float>(d));
            }
        }
        if (best < C(limit) - C(0.0001f) || best > C(limit) + C(0.0001f))       // fsub / fadd dword: the float 1e-4
            return static_cast<X>(std::sqrt(best)) / C(b.featherDistance);
        return C(1.0f);
    }
    X polylineWithin(const RtBoundary &r, float wx, float wz) const
    {
        const Boundary &b = *r.b;
        if (wx < r.ex0 || wx > r.ex1 || wz < r.ez0 || wz > r.ez1) return C(0.0f);
        const std::vector<Vec2> &p = b.points;
        const int cnt = static_cast<int>(p.size());
        X best = C(b.width) * C(b.width);
        const float limit = static_cast<float>(best);
        for (int i = 0; i < cnt; ++i)
        {
            const X d = (C(wx) - C(p[static_cast<size_t>(i)].x)) * (C(wx) - C(p[static_cast<size_t>(i)].x)) +
                        (C(wz) - C(p[static_cast<size_t>(i)].z)) * (C(wz) - C(p[static_cast<size_t>(i)].z));
            if (d < best) best = C(static_cast<float>(d));
        }
        for (int i = 0; i + 1 < cnt; ++i)
        {
            const float x0 = p[static_cast<size_t>(i)].x, z0 = p[static_cast<size_t>(i)].z;
            const float dx = static_cast<float>(C(p[static_cast<size_t>(i) + 1].x) - C(x0));
            const float dz = static_cast<float>(C(p[static_cast<size_t>(i) + 1].z) - C(z0));
            const float u = static_cast<float>(((C(wx) - C(x0)) * C(dx) + (C(wz) - C(z0)) * C(dz)) / (C(dx) * C(dx) + C(dz) * C(dz)));
            if (0.0f <= u && u <= 1.0f)
            {
                const X px = C(wx) - (C(dx) * C(u) + C(x0));
                const X pz = C(wz) - (C(dz) * C(u) + C(z0));
                const X d = px * px + pz * pz;
                if (d < best) best = C(static_cast<float>(d));
            }
        }
        if (best < C(limit))
        {
            const X nfx = (C(1.0f) - C(b.featherDistance)) * C(b.width);
            const float nf = static_cast<float>(nfx);
            if (nfx * C(nf) <= best)
                return C(1.0f) - (static_cast<X>(std::sqrt(best)) - C(nf)) / (C(b.width) - C(nf));
            return C(1.0f);
        }
        return C(0.0f);
    }
    X boundaryWithin(const RtBoundary &r, float wx, float wz) const
    {
        switch (r.b->kind)
        {
        case Boundary::Circle: return circleWithin(r, wx, wz);
        case Boundary::Rectangle: return rectWithin(r, wx, wz);
        case Boundary::Polygon: return polygonWithin(r, wx, wz);
        default: return polylineWithin(r, wx, wz);
        }
    }

    // ---- filters -------------------------------------------------------------------------------------------------------------------
    // shared tail of FilterHeight / FilterFractal / FilterSlope: feathered interpolant between low and high
    static X interpolant(float v, float lo, float hi, float feather)
    {
        if (v <= lo || hi <= v) return C(0.0f);
        const X fe = (C(hi) - C(lo)) * C(feather) * C(0.5f);
        if (C(v) < C(lo) + fe) return (C(v) - C(lo)) / fe;
        if (C(hi) - fe < C(v)) return (C(hi) - C(v)) / fe;
        return C(1.0f);
    }
    // FilterBitmap::isWithin(worldX, worldZ, x, z, chunkData). The layer's extent (Layer +0x54..+0x60) is copied into the filter by
    // Layer::affect (filter type 5: +0x28 minX, +0x2c minZ, +0x30 maxX, +0x34 maxZ). Bilinear sample of the first byte of
    // each pixel at memory row (height - y - 1) (TargaFormat stored the file's rows reversed, so that is file row y counted from the bottom
    // of the picture: world z grows with the picture's rows from the bottom up), then the feathered interpolant times the sample (the original returns
    // `interpolant * bitmapHeight`). The original dereferences a null family when the id is unknown (crash): the stock value 1 is returned.
    X bitmapWithin(const Filter &f, const RtLayer &L, float wx, float wz) const
    {
        const TerrainImage *img = nullptr;
        for (const BitmapFamily &bf : impl.t.bitmaps())
            if (bf.id == f.familyId)
            {
                img = impl.image(bf.file);
                break;
            }
        if (!img || img->width <= 0 || img->height <= 0) return C(1.0f);
        const int w = img->width, h = img->height, stride = img->pitch;
        const float rw = L.ext[2] - L.ext[0];                       // +0x30 - +0x28 (stored as float)
        const float rh = L.ext[3] - L.ext[1];                       // +0x34 - +0x2c
        const float limX = static_cast<float>(C(w) - C(1.0f));
        const float vx = static_cast<float>((C(w) / C(rw)) * (C(wx) - C(L.ext[0])));
        const float lx = vx <= limX ? vx : limX;
        const float limY = static_cast<float>(C(h) - C(1.0f));
        const float vy = static_cast<float>((C(h) / C(rh)) * (C(wz) - C(L.ext[1])));
        const float ly = vy <= limY ? vy : limY;
        const int ix = static_cast<int>(lx), iy = static_cast<int>(ly);                  // __ftol: truncation
        const int x1 = (ix + 1 <= w - 1) ? ix + 1 : w - 1;
        const int y1 = (iy + 1 <= h - 1) ? iy + 1 : h - 1;
        const int bpp = stride / w;
        const int row0 = (h - iy - 1) * stride, row1 = (h - y1 - 1) * stride;
        auto at = [&](int off) -> int { return (off >= 0 && static_cast<size_t>(off) < img->data.size()) ? img->data[static_cast<size_t>(off)] : 0; };
        const int v00 = at(row0 + bpp * ix), v10 = at(row0 + bpp * x1), v01 = at(row1 + bpp * ix), v11 = at(row1 + bpp * x1);
        const X k = C(kByteToUnit);
        const X fx = C(lx) - C(ix), fy = C(ly) - C(iy);
        const X A = C(1.0f) - fx, Cc = C(1.0f) - fy;
        const X t1 = (fy * A) * (C(v01) * k);
        const X t2 = (fy * fx) * (C(v11) * k);
        const X t3 = (Cc * A) * (C(v00) * k);
        const X t4 = (Cc * fx) * (C(v10) * k);
        X V = ((t1 + t2) + t3) + t4;
        if (V == C(1.0f)) V = C(0.9999899864196777f);
        const float lo = f.low, hi = f.high;
        if (V <= C(lo) || !(V < C(hi))) return C(0.0f) * V;
        const X fe = (C(hi) - C(lo)) * C(f.featherDistance) * C(0.5f);
        if (V < C(lo) + fe) return ((V - C(lo)) / fe) * V;
        if (C(hi) - fe < V) return ((C(hi) - V) / fe) * V;
        return C(1.0f) * V;
    }
    X filterWithin(const RtFilter &r, const RtLayer &L, float wx, float wz, int x, int z) const
    {
        const Filter &f = *r.f;
        switch (f.kind)
        {
        case Filter::Height:
            return interpolant(chunkData.heightMap->at(x, z), f.low, f.high, f.featherDistance);
        case Filter::Fractal:
        {
            const X v = fractalValue(f.familyId, wx, wz, x, z);
            const float vf = static_cast<float>(v * C(f.scaleY));
            return interpolant(vf, f.low, f.high, f.featherDistance);
        }
        case Filter::Slope:         // vertex normal y between the cosines
            return interpolant(chunkData.vertexNormalMap->at(x, z).y, r.lowCos, r.highCos, f.featherDistance);
        case Filter::Direction:
        {
            const Vec3f &nrm = chunkData.vertexNormalMap->at(x, z);
            const X dirx = static_cast<X>(x87::directionValue(static_cast<double>(nrm.x), static_cast<double>(nrm.z), kInvTwoPi));
            const float dir = static_cast<float>(dirx);
            const float lo = r.lowCos, hi = r.highCos;                    // +0x28, +0x24
            if (dirx < C(lo) || dir > hi) return C(0.0f);
            const X fe = (C(hi) - C(lo)) * C(f.featherDistance) * C(0.5f);
            const X a = fe + C(lo);
            if (a <= C(dir) && C(dir) <= C(hi) - fe) return C(1.0f);
            const float d1 = static_cast<float>(C(hi) - C(dir));
            const float d2 = static_cast<float>(C(dir) - C(lo));
            X m = fe;
            if (C(d1) < m) m = C(d1);
            if (C(d2) < m) m = C(d2);
            return m / fe;
        }
        case Filter::Shader:
            return static_cast<int>(chunkData.shaderMap->at(x, z).familyId) == f.familyId ? C(1.0f) : C(0.0f);
        default:                    // FilterBitmap
            return bitmapWithin(f, L, wx, wz);
        }
    }
    static bool needsNormals(const Filter &f) { return f.kind == Filter::Slope || f.kind == Filter::Direction; }
    static bool needsShaders(const Filter &f) { return f.kind == Filter::Shader; }

    // ---- colour ops ----------------------------------------------------------------------------------------------------------------
    // computeColor(out, base, color, operation, amount)
    static PackedRgb computeColor(const PackedRgb &base, const PackedRgb &color, int op, float amount)
    {
        uint8_t c[3] = {color.r, color.g, color.b};
        const uint8_t bs[3] = {base.r, base.g, base.b};
        uint8_t o[3];
        uint8_t scaled[3] = {c[0], c[1], c[2]};
        if (amount < 1.0f)
            for (int i = 0; i < 3; ++i) scaled[i] = static_cast<uint8_t>(static_cast<int>(C(static_cast<int>(c[i])) * C(amount)));
        switch (op)
        {
        case 1:
            for (int i = 0; i < 3; ++i)
            {
                const int s = static_cast<int>(bs[i]) + scaled[i];
                o[i] = static_cast<uint8_t>(s > 255 ? 255 : s);
            }
            break;
        case 2:
            for (int i = 0; i < 3; ++i)
            {
                const int s = static_cast<int>(bs[i]) - scaled[i];
                o[i] = static_cast<uint8_t>(s < 0 ? 0 : s);
            }
            break;
        case 3:
        {
            const float inv = static_cast<float>(C(1.0f) - C(amount));
            for (int i = 0; i < 3; ++i)
                o[i] = static_cast<uint8_t>(static_cast<int>((C(static_cast<int>(c[i])) + C(static_cast<int>(bs[i]))) * C(0.5f) * C(amount) + C(inv) * C(static_cast<int>(bs[i]))));
            break;
        }
        case 4:     // Fatal("invalid operation") in the original
            o[0] = scaled[0];
            o[1] = scaled[1];
            o[2] = scaled[2];
            break;
        default:
        {
            const X inv = C(1.0f) - C(amount);
            for (int i = 0; i < 3; ++i)
                o[i] = static_cast<uint8_t>(static_cast<int>(C(static_cast<int>(c[i])) * C(amount) + C(static_cast<int>(bs[i])) * inv));
            break;
        }
        }
        PackedRgb r = {o[0], o[1], o[2]};
        return r;
    }

    // ---- affectors -----------------------------------------------------------------------------------------------------------------
    static bool affectsHeight(const Affector &a)
    {
        return a.kind == Affector::HeightConstant || a.kind == Affector::HeightFractal || a.kind == Affector::HeightTerrace ||
               a.kind == Affector::Road || a.kind == Affector::River;
    }
    static bool affectsShader(const Affector &a)
    {
        return a.kind == Affector::ShaderConstant || a.kind == Affector::ShaderReplace || a.kind == Affector::Road || a.kind == Affector::River;
    }

    // AffectorFloraStatic::affect / AffectorFloraDynamic::affect. Both draw from the chunk's legacy random generator.
    void floraAffect(const Affector &a, Array2d<FloraInfo> *map, bool dynamic, int x, int z, float amount)
    {
        if (!(0.0f < amount)) return;
        FloraInfo none = {0, 0};
        if (a.removeAll)
        {
            map->at(x, z) = none;
            return;
        }
        FloraInfo info = none;
        float density = 0.0f;
        bool found = false;
        if (!dynamic)
        {
            for (const FloraFamily &f : impl.t.flora())
                if (f.id == a.familyId)
                {
                    found = true;
                    density = f.density;
                    info.a = static_cast<uint8_t>(a.familyId);
                    break;
                }
        }
        else
        {
            for (const RadialFamily &f : impl.t.radials())
                if (f.id == a.familyId)
                {
                    found = true;
                    density = f.density;
                    if (!f.children.empty()) info.a = static_cast<uint8_t>(a.familyId);
                    break;
                }
        }
        if (!found) density = 0.0f;
        const float thr = a.densityOverride ? a.densityValue : density;
        const int r = ran1();
        if (C(thr) * C(amount) < mulInt(r, kRandomToUnit)) return;
        if (info.a != 0)
        {
            if (a.operation == 0)
            {
                if (static_cast<int>(map->at(x, z).a) == a.familyId) map->at(x, z) = none;
            }
            else if (a.operation == 1)
            {
                const float cc = static_cast<float>(mulInt(ran1(), kRandomToUnit));
                info.b = static_cast<uint8_t>(static_cast<int>(C(cc) * C(255.0f)));
                map->at(x, z) = info;
            }
        }
    }

    // AffectorRoad / AffectorRiver and their shared AffectorBoundaryPoly::find
    struct FindData { float height = 0, dist = 0, t = 0, length = 0; };

    // HeightData accessors (an empty HeightData answers 0 points and the zero vector)
    static int hdCount(const Affector &a, int seg)
    {
        return a.heightData.segments.empty() || seg < 0 || seg >= static_cast<int>(a.heightData.segments.size()) ? 0 : static_cast<int>(a.heightData.segments[static_cast<size_t>(seg)].size());
    }
    static Vec3 hdPoint(const Affector &a, int seg, int idx)
    {
        if (a.heightData.segments.empty() || seg < 0 || seg >= static_cast<int>(a.heightData.segments.size())) return Vec3();
        const std::vector<Vec3> &s = a.heightData.segments[static_cast<size_t>(seg)];
        return idx >= 0 && idx < static_cast<int>(s.size()) ? s[static_cast<size_t>(idx)] : Vec3();
    }
    // HeightData segment find(point, out): clamp the point to the segment's bounding box, pick the dominant axis, walk the polyline
    static bool hdFind(const std::vector<Vec3> &s, float px, float pz, float *out)
    {
        const int cnt = static_cast<int>(s.size());
        if (cnt == 0) return false;
        const Vec3 &first = s.front(), &last = s.back();
        const float minX = first.x <= last.x ? first.x : last.x;
        const float minZ = first.z <= last.z ? first.z : last.z;
        const float maxX = last.x <= first.x ? first.x : last.x;
        const float maxZ = last.z <= first.z ? first.z : last.z;
        float cx = minX, cz = minZ;
        if (minX <= px)
        {
            cx = px;
            if (maxX < px) cx = maxX;
        }
        if (minZ <= pz)
        {
            cz = pz;
            if (maxZ < pz) cz = maxZ;
        }
        const float dx = static_cast<float>(C(last.x) - C(first.x));
        const float dz = static_cast<float>(C(last.z) - C(first.z));
        const bool zDominant = std::fabs(dz) > std::fabs(dx);
        const float c = zDominant ? cz : cx;
        const bool descending = zDominant ? (dz < 0.0f) : (dx < 0.0f);
        auto key = [&](int i) { return zDominant ? s[static_cast<size_t>(i)].z : s[static_cast<size_t>(i)].x; };
        if (!descending)
        {
            int cur = 0, prev = 0;
            while (cur != cnt && key(cur) < c)
            {
                prev = cur;
                ++cur;
            }
            if (cur == cnt) cur = cnt - 1;
            const Vec3 &P = s[static_cast<size_t>(prev)], &Q = s[static_cast<size_t>(cur)];
            *out = static_cast<float>((C(Q.y) - C(P.y)) * ((C(c) - C(key(prev))) / (C(key(cur)) - C(key(prev)))) + C(P.y));
            return true;
        }
        int a = cnt, b = cnt;
        for (;;)
        {
            if (a == 0) break;
            if (key(a - 1) >= c) break;
            b = a;
            --a;
        }
        const int ai = a > 0 ? a - 1 : 0;
        const Vec3 &A = s[static_cast<size_t>(ai)], &B = s[static_cast<size_t>(b - 1)];
        *out = static_cast<float>((C(A.y) - C(B.y)) * ((C(c) - C(key(b - 1))) / (C(key(ai)) - C(key(b - 1)))) + C(B.y));
        return true;
    }
    // AffectorBoundaryPoly::find
    bool polyFind(const RtAffector &r, float px, float pz, float width2, FindData &fd) const
    {
        const Affector &a = *r.a;
        const int cnt = static_cast<int>(a.points.size());
        if (cnt == 0) return false;
        float best = static_cast<float>(C(width2) * C(width2));
        const float limit = best;
        for (int i = 0; i < cnt; ++i)
        {
            const X dx = C(px) - C(a.points[static_cast<size_t>(i)].x);      // fsub: kept in the register, only the sum of squares is stored
            const X dz = C(pz) - C(a.points[static_cast<size_t>(i)].z);
            const X d = dz * dz + dx * dx;                                     // fcom: the register value is compared, then stored
            if (d < C(best))
            {
                fd.t = r.totals[static_cast<size_t>(i)];
                best = static_cast<float>(d);
                if (i == cnt - 1)
                {
                    const int num = hdCount(a, i - 1);
                    fd.height = hdPoint(a, i - 1, num - 1).y;
                }
                else
                    fd.height = hdPoint(a, i, 0).y;
            }
        }
        bool found = false;
        int seg = 0;
        float lx = 0, lz = 0;
        for (int i = 0; i + 1 < cnt; ++i)
        {
            const float sx = a.points[static_cast<size_t>(i)].x, sz = a.points[static_cast<size_t>(i)].z;
            // dx / dz are stored as floats (fst) for the numerator and the later point computation, but the denominator
            // squares the unrounded register copies
            const X dxr = C(a.points[static_cast<size_t>(i) + 1].x) - C(sx);
            const X dzr = C(a.points[static_cast<size_t>(i) + 1].z) - C(sz);
            const float dx = static_cast<float>(dxr);
            const float dz = static_cast<float>(dzr);
            const float u = static_cast<float>(((C(px) - C(sx)) * C(dx) + (C(pz) - C(sz)) * C(dz)) / (dzr * dzr + dxr * dxr));
            if (0.0f <= u && u <= 1.0f)
            {
                const float qx = static_cast<float>(C(dx) * C(u) + C(sx));
                const float qz = static_cast<float>(C(dz) * C(u) + C(sz));
                const X d = (C(px) - C(qx)) * (C(px) - C(qx)) + (C(pz) - C(qz)) * (C(pz) - C(qz));   // fcom on the register value
                if (d < C(best))
                {
                    found = true;
                    fd.t = static_cast<float>(C(u) * C(r.lengths[static_cast<size_t>(i) + 1]) + C(r.totals[static_cast<size_t>(i)]));
                    best = static_cast<float>(d);
                    lx = qx;
                    lz = qz;
                    seg = i;
                }
            }
        }
        if (!(best < limit)) return false;
        fd.dist = static_cast<float>(std::sqrt(C(best)));
        fd.length = r.totals.empty() ? 0.0f : r.totals.back();
        if (found)
        {
            float hv = 0.0f;
            if (a.heightData.segments.empty() || seg >= static_cast<int>(a.heightData.segments.size()) || !hdFind(a.heightData.segments[static_cast<size_t>(seg)], lx, lz, &hv))
                fd.height = 0.0f;       // the original raises a "missing heights" flag and uses a zero height
            else
                fd.height = hv;
        }
        return true;
    }
    static bool insideExtent(const RtAffector &r, float wx, float wz)
    {
        return !(wx < r.ext[0] || wx > r.ext[2] || wz < r.ext[1] || wz > r.ext[3]);
    }
    void clearFlora(int x, int z)
    {
        const FloraInfo none = {0, 0};
        chunkData.floraStaticCollidableMap->at(x, z) = none;
        chunkData.floraStaticNonCollidableMap->at(x, z) = none;
        chunkData.floraDynamicNearMap->at(x, z) = none;
        chunkData.floraDynamicFarMap->at(x, z) = none;
    }
    void stampShader(int familyId, int x, int z)
    {
        ShaderInfo info = chooseShader(familyId);
        setChildChoice(info, randomReal01());
        chunkData.shaderMap->at(x, z) = info;
    }
    void roadAffect(const RtAffector &r, float wx, float wz, int x, int z, float amount)
    {
        const Affector &a = *r.a;
        // The first test of road and river in the original reads a static flag that is initialised to 1 and never written, so it is always on.
        if (amount <= 0.0f) return;
        if (!insideExtent(r, wx, wz)) return;
        const float width2 = static_cast<float>(C(a.width) * C(0.5f));
        const float h0 = chunkData.heightMap->at(x, z);
        FindData fd;
        if (!polyFind(r, wx, wz, width2, fd)) return;
        const float dist = std::fabs(fd.dist);
        // `fld feather; fsubr 1.0; fmul width2` is compared in the register (fcomp st(1)), never stored
        const X core = (C(1.0f) - C(a.featherDistance)) * C(width2);
        if (dist < 0.0f || C(dist) > core)
            chunkData.heightMap->at(x, z) = static_cast<float>((C(h0) - C(fd.height)) * (C(dist) / C(width2)) + C(fd.height));
        else
        {
            chunkData.heightMap->at(x, z) = fd.height;
            clearFlora(x, z);
        }
        const X shaderCore = (C(1.0f) - C(a.shaderFeatherDistance)) * C(width2);   // register, as `core`
        if (0.0f <= dist && C(dist) <= shaderCore) stampShader(a.familyId, x, z);
    }
    void riverAffect(const RtAffector &r, float wx, float wz, int x, int z, float amount)
    {
        const Affector &a = *r.a;
        if (amount <= 0.0f) return;
        if (!insideExtent(r, wx, wz)) return;
        const float width2 = static_cast<float>(C(a.width) * C(0.5f));
        const float h0 = chunkData.heightMap->at(x, z);
        FindData fd;
        if (!polyFind(r, wx, wz, width2, fd)) return;
        const float dist = std::fabs(fd.dist);
        const float desired = static_cast<float>(C(fd.height) - C(a.trenchDepth));
        const X wv = r.river->value1Original<X>(fd.t);
        const float subWidth = static_cast<float>(wv * C(width2));
        const X fe = (C(1.0f) - C(a.featherDistance)) * C(subWidth);         // compared in the register, never stored
        if (C(dist) > fe)
        {
            if (dist > subWidth) return;
            const X q = C(dist) / C(subWidth);                       // fdiv; fld st0; fmulp -> q * q, then (h0 - desired) * (q * q) + desired
            chunkData.heightMap->at(x, z) = static_cast<float>((C(h0) - C(desired)) * (q * q) + C(desired));
            stampShader(a.familyId, x, z);
        }
        else
        {
            chunkData.heightMap->at(x, z) = desired;
            stampShader(a.familyId2, x, z);
            clearFlora(x, z);
        }
    }

    void affect(const RtAffector &ra, float wx, float wz, int x, int z, float amount)
    {
        const Affector &a = *ra.a;
        switch (a.kind)
        {
        case Affector::HeightConstant:
        {
            if (!(0.0f < amount)) return;
            float &h = chunkData.heightMap->at(x, z);
            const X H = C(a.height), A = C(amount), cur = C(h);
            X r;
            switch (a.operation)
            {
            case 1: r = A * H + cur; break;
            case 2: r = cur - A * H; break;
            case 3: r = (cur * H - cur) * A + cur; break;
            case 4: r = C(0.0f); break;
            default: r = A * H + (C(1.0f) - A) * cur; break;
            }
            h = static_cast<float>(r);
            break;
        }
        case Affector::HeightFractal:
        {
            if (amount <= 0.0f) return;
            X v = fractalValue(a.familyId, wx, wz, x, z) * C(a.height);
            float &h = chunkData.heightMap->at(x, z);
            X cur = C(h);
            const X A = C(amount);
            switch (a.operation)
            {
            case 1: cur = v * A + cur; break;
            case 2: cur = cur - v * A; break;
            case 3: v = cur * v; v = v - cur; cur = v * A + cur; break;
            case 4: break;
            default: v = v - cur; cur = v * A + cur; break;
            }
            h = static_cast<float>(cur);
            break;
        }
        case Affector::HeightTerrace:
        {
            const float step = a.height;
            if (!(0.0f < amount) || !(0.0f < step)) return;
            float &hh = chunkData.heightMap->at(x, z);
            const float h = hh;
            const X m = C(std::fmod(static_cast<double>(h), static_cast<double>(step)));
            const X low = C(h) - (0.0f <= h ? m : m + C(step));
            const float mid = static_cast<float>(C(step) * C(a.fraction) + low);
            X res = low;
            if (mid < h)
            {
                const float highF = static_cast<float>(C(step) + low);
                const float lowF = static_cast<float>(low);
                res = (C(highF) - C(lowF)) * ((C(h) - C(mid)) / (C(highF) - C(mid))) + C(lowF);
            }
            hh = static_cast<float>((res - C(h)) * C(amount) + C(h));
            break;
        }
        case Affector::ShaderConstant:
        {
            if (!(0.0f < amount)) return;
            ShaderInfo info = chooseShader(a.familyId);
            const float fc = a.useFeatherClamp ? a.featherClamp : familyFeatherClamp(a.familyId);
            if (fc <= amount)
            {
                setChildChoice(info, randomReal01());
                chunkData.shaderMap->at(x, z) = info;
            }
            break;
        }
        case Affector::ShaderReplace:
        {
            if (!(0.0f < amount)) return;
            const ShaderInfo base = chunkData.shaderMap->at(x, z);
            if (static_cast<int>(base.familyId) == a.familyId)
            {
                ShaderInfo info = chooseShader(a.familyId2);
                const float fc = a.useFeatherClamp ? a.featherClamp : familyFeatherClamp(a.familyId2);
                if (fc <= amount)
                {
                    setChildChoice(info, getChildChoice(base));
                    chunkData.shaderMap->at(x, z) = info;
                }
            }
            break;
        }
        case Affector::ColorConstant:
        {
            if (!(0.0f < amount)) return;
            const PackedRgb color = {a.rgb[0], a.rgb[1], a.rgb[2]};
            chunkData.colorMap->at(x, z) = computeColor(chunkData.colorMap->at(x, z), color, a.operation, amount);
            break;
        }
        case Affector::ColorRampHeight:
        {
            const TerrainImage *img = impl.image(a.image);
            if (!img || !(0.0f < amount)) return;
            const float h = chunkData.heightMap->at(x, z);
            if (h < a.height || h > a.highHeight) return;
            const PackedRgb base = chunkData.colorMap->at(x, z);
            const X t = (C(h) - C(a.height)) / (C(a.highHeight) - C(a.height));
            const int idx = static_cast<int>(t * C(img->width - 1));
            chunkData.colorMap->at(x, z) = computeColor(base, img->getPixel(idx, 0), a.operation, amount);
            break;
        }
        case Affector::ColorRampFractal:
        {
            const TerrainImage *img = impl.image(a.image);
            if (!img || !(0.0f < amount)) return;
            const PackedRgb base = chunkData.colorMap->at(x, z);
            const X v = fractalValue(a.familyId, wx, wz, x, z);
            const int idx = static_cast<int>(C(img->width - 1) * v);
            chunkData.colorMap->at(x, z) = computeColor(base, img->getPixel(idx, 0), a.operation, amount);
            break;
        }
        case Affector::FloraStaticCollidable:       // map selected by the overrides
            floraAffect(a, chunkData.floraStaticCollidableMap, false, x, z, amount);
            break;
        case Affector::FloraStaticNonCollidable:
            floraAffect(a, chunkData.floraStaticNonCollidableMap, false, x, z, amount);
            break;
        case Affector::FloraDynamicNear:
            floraAffect(a, chunkData.floraDynamicNearMap, true, x, z, amount);
            break;
        case Affector::FloraDynamicFar:
            floraAffect(a, chunkData.floraDynamicFarMap, true, x, z, amount);
            break;
        case Affector::Environment:
        {
            if (!(0.0f < amount)) return;
            const std::vector<EnvironmentFamily> &fam = impl.t.environments();
            for (const EnvironmentFamily &f : fam)
                if (f.id == a.familyId)
                {
                    const float thr = a.useFeatherClamp ? a.featherClamp : f.featherClamp;
                    if (thr <= amount) chunkData.environmentMap->at(x, z).a = static_cast<uint8_t>(a.familyId);
                    break;
                }
            break;
        }
        case Affector::Exclude:
            if (0.0f < amount) chunkData.excludeMap->at(x, z) = 1;
            break;
        case Affector::Passable:
            if (a.passableThreshold < amount) chunkData.passableMap->at(x, z) = a.passable ? 1 : 0;
            break;
        case Affector::Road: roadAffect(ra, wx, wz, x, z, amount); break;
        case Affector::River: riverAffect(ra, wx, wz, x, z, amount); break;
        default:
            break;
        }
    }

    // generatePlaneAndVertexNormals -
    struct V3 { float x, y, z; };
    static V3 sub(const Vec3f &a, const Vec3f &b)
    {
        V3 r = {static_cast<float>(C(a.x) - C(b.x)), static_cast<float>(C(a.y) - C(b.y)), static_cast<float>(C(a.z) - C(b.z))};
        return r;
    }
    // The original builds the vector from the three cross products in exactly this operand order
    static V3 crossBin(const V3 &p, const V3 &q)     // (p.z*q.y - p.y*q.z, q.z*p.x - p.z*q.x, p.y*q.x - q.y*p.x) == q x p
    {
        V3 r = {static_cast<float>(C(p.z) * C(q.y) - C(p.y) * C(q.z)), static_cast<float>(C(q.z) * C(p.x) - C(p.z) * C(q.x)),
                static_cast<float>(C(p.y) * C(q.x) - C(q.y) * C(p.x))};
        return r;
    }
    static void addTo(Vec3f &d, const V3 &s)
    {
        d.x = static_cast<float>(C(s.x) + C(d.x));
        d.y = static_cast<float>(C(s.y) + C(d.y));
        d.z = static_cast<float>(C(s.z) + C(d.z));
    }
    void generatePlaneAndVertexNormals()
    {
        Array2d<float> &hm = *chunkData.heightMap;
        Array2d<Vec3f> &pos = *chunkData.vertexPositionMap;
        Array2d<Vec3f> &nrm = *chunkData.vertexNormalMap;
        const float dist = chunkData.distanceBetweenPoles;
        for (int zz = 0; zz < n; ++zz)
            for (int xx = 0; xx < n; ++xx)
            {
                Vec3f &p = pos.at(xx, zz);
                p.x = static_cast<float>(C(xx) * C(dist) + C(chunkData.startX));
                p.y = static_cast<float>(C(hm.at(xx, zz)) + C(chunkData.startY));
                p.z = static_cast<float>(C(zz) * C(dist) + C(chunkData.startZ));
            }
        std::memset(nrm.data, 0, static_cast<size_t>(n) * n * sizeof(Vec3f));
        for (int zz = 0; zz + 1 < n; ++zz)
            for (int xx = 0; xx + 1 < n; ++xx)
            {
                const Vec3f &p01 = pos.at(xx, zz + 1), &p11 = pos.at(xx + 1, zz + 1), &p10 = pos.at(xx + 1, zz), &p00 = pos.at(xx, zz);
                const V3 v1 = sub(p11, p01);          // pos(x+1,z+1) - pos(x,z+1)
                const V3 v2 = sub(p01, p10);          // pos(x,z+1)   - pos(x+1,z)
                const V3 n1 = crossBin(v1, v2);
                const V3 v3 = sub(p00, p10);          // pos(x,z)     - pos(x+1,z)
                const V3 w = sub(p10, p01);           // pos(x+1,z)   - pos(x,z+1)
                const V3 n2 = crossBin(v3, w);
                addTo(nrm.at(xx, zz + 1), n1);
                addTo(nrm.at(xx + 1, zz + 1), n1);
                addTo(nrm.at(xx + 1, zz), n1);
                addTo(nrm.at(xx + 1, zz), n2);
                addTo(nrm.at(xx, zz), n2);
                addTo(nrm.at(xx, zz + 1), n2);
            }
        for (int zz = 0; zz < n; ++zz)
            for (int xx = 0; xx < n; ++xx)
            {   // Vector::normalize
                Vec3f &v = nrm.at(xx, zz);
                const X mag = static_cast<X>(std::sqrt((C(v.z) * C(v.z) + C(v.x) * C(v.x)) + C(v.y) * C(v.y)));
                if (mag < C(9.999999747378752e-06f)) continue;
                const X inv = C(1.0f) / mag;
                v.x = static_cast<float>(inv * C(v.x));
                v.y = static_cast<float>(inv * C(v.y));
                v.z = static_cast<float>(inv * C(v.z));
            }
    }

    // synchronizeShaders -
    void synchronizeShaders()
    {
        Array2d<ShaderInfo> &sm = *chunkData.shaderMap;
        const int pad = chunkData.upperPad;
        const int h = sm.height - pad, w = sm.width - pad;
        auto mod4 = [](int v) { return v % 4; };     // C remainder: (z - 1) % 4 in {-1 .. 3}
        for (int z = 0; z < h; ++z)
            for (int x = 0; x < w; ++x)
            {
                const int nz = (pad - mod4(z - 1)) + z;
                const int nx = (pad - mod4(x - 1)) + x;
                ShaderInfo old = sm.at(x, z);
                ShaderInfo nw = sm.at(nx, nz);
                setChildChoice(nw, getChildChoice(old));
                sm.at(x, z) = nw;
            }
    }

    // Layer::affect
    void layerAffect(const RtLayer &L, const float *prevMap, const int prevWidth)
    {
        if (L.activeAffectorCount == 0 && L.activeSublayerCount == 0) return;
        if (L.hasExtent)
        {
            if (L.ext[2] < chunkData.extentMinX) return;
            if (chunkData.extentMaxX < L.ext[0]) return;
            if (L.ext[3] < chunkData.extentMinZ) return;
            if (L.ext[1] > chunkData.extentMaxZ) return;
        }
        const bool onlySub = L.activeBoundaryCount == 0 && L.activeFilterCount == 0 && L.activeAffectorCount == 0;
        // normals / shaders needed by this layer's filters
        if (L.activeFilterCount > 0)
            for (const RtFilter &f : L.filters)
                if (f.f->hdr.active && needsNormals(*f.f))
                {
                    if (chunkData.normalsDirty)
                    {
                        generatePlaneAndVertexNormals();
                        chunkData.normalsDirty = 0;
                    }
                    break;
                }
        if (L.activeAffectorCount > 0)
            for (const RtFilter &f : L.filters)
                if (f.f->hdr.active && needsShaders(*f.f) && chunkData.shadersDirty)
                {
                    synchronizeShaders();
                    chunkData.shadersDirty = 0;
                }

        std::vector<float> amount;
        bool affectSub = onlySub;
        if (!onlySub)
        {
            if (L.activeSublayerCount > 0) amount.assign(static_cast<size_t>(n) * n, 0.0f);
            for (int z = 0; z < n; ++z)
                for (int x = 0; x < n; ++x)
                {
                    const float prev = prevMap[static_cast<size_t>(z) * prevWidth + x];
                    const float wx = static_cast<float>(C(x) * C(chunkData.distanceBetweenPoles) + C(chunkData.startX));
                    const float wz = static_cast<float>(C(z) * C(chunkData.distanceBetweenPoles) + C(chunkData.startZ));
                    float fuzzy = 0.0f;
                    bool any = false;
                    if (L.activeBoundaryCount > 0 && !L.boundaries.empty())
                    {
                        for (const RtBoundary &b : L.boundaries)
                        {
                            if (!b.b->hdr.active) continue;
                            any = true;
                            const X raw = featherFn(b.b->featherFunction, boundaryWithin(b, wx, wz));
                            if (!(raw <= C(fuzzy))) fuzzy = static_cast<float>(raw);
                            if (fuzzy == 1.0f) break;
                        }
                    }
                    if (!any) fuzzy = 1.0f;
                    if (L.invertBoundaries) fuzzy = static_cast<float>(C(1.0f) - C(fuzzy));
                    if (0.0f < fuzzy)
                    {
                        if (L.activeFilterCount > 0)
                            for (const RtFilter &f : L.filters)
                            {
                                if (!f.f->hdr.active) continue;
                                const X raw = featherFn(f.f->featherFunction, filterWithin(f, L, wx, wz, x, z));
                                if (!(C(fuzzy) <= raw)) fuzzy = static_cast<float>(raw);
                                if (fuzzy == 0.0f) break;
                            }
                        if (L.invertFilters) fuzzy = static_cast<float>(C(1.0f) - C(fuzzy));
                        if (0.0f < fuzzy)
                        {
                            affectSub = true;
                            if (L.activeAffectorCount > 0)
                            {
                                const float amt = static_cast<float>(C(fuzzy) * C(prev));
                                int affIndex = 0;
                                for (const RtAffector &a : L.affectors)
                                {
                                    if (impl.debugLayer == L.l && impl.debugAffLimit >= 0 && affIndex++ >= impl.debugAffLimit) break;
                                    if (!a.a->hdr.active) continue;
                                    affect(a, wx, wz, x, z, amt);
                                    if (affectsHeight(*a.a)) chunkData.normalsDirty = 1;
                                    if (affectsShader(*a.a)) chunkData.shadersDirty = 1;
                                }
                            }
                        }
                    }
                    if (L.activeSublayerCount > 0) amount[static_cast<size_t>(z) * n + x] = static_cast<float>(C(fuzzy) * C(prev));
                }
        }
        if (affectSub && L.activeSublayerCount > 0)
        {
            int childIndex = 0;
            for (const RtLayer &c : L.sub)
            {
                if (impl.debugLayer == L.l && impl.debugChildLimit >= 0 && childIndex++ >= impl.debugChildLimit) break;
                if (c.l->hdr.active)
                {
                    if (onlySub) layerAffect(c, prevMap, prevWidth);
                    else layerAffect(c, amount.data(), n);
                }
            }
        }
    }

    // TerrainGenerator::affect -
    void affect()
    {
        if (static_cast<int>(impl.ones.size()) < n * n) impl.ones.assign(static_cast<size_t>(n) * n, 1.0f);
        chunkData.extentMinX = chunkData.startX;
        chunkData.extentMinZ = chunkData.startZ;
        chunkData.normalsDirty = 1;
        chunkData.shadersDirty = 1;
        const X span = C(n - 1) * C(chunkData.distanceBetweenPoles);           // the span stays in the register
        chunkData.extentMaxX = static_cast<float>(span + C(chunkData.startX));
        chunkData.extentMaxZ = static_cast<float>(span + C(chunkData.startZ));
        int limit = impl.debugTopLimit;
        for (const RtLayer &l : impl.top)
        {
            if (limit == 0) break;
            if (l.l->hdr.active) layerAffect(l, impl.ones.data(), n);
            if (limit > 0) --limit;
        }
        // the run time layers follow the file's own (TerrainGenerator +0x4c array order); a layer that was not prepared yet has no active items and returns at once
        if (limit != 0)
        {
            impl.syncRuntimeExtents();
            for (const ChunkGenerator::Impl::RuntimeLayer &rl : impl.runtime)
                if (rl.layer->hdr.active) layerAffect(rl.rt, impl.ones.data(), n);
        }
        if (chunkData.normalsDirty)
        {
            generatePlaneAndVertexNormals();
            chunkData.normalsDirty = 0;
        }
        if (chunkData.shadersDirty)
        {
            synchronizeShaders();
            chunkData.shadersDirty = 0;
        }
    }

    // TerrainGenerator::generateChunk
    void generate()
    {
        if (!impl.groupsPrepared) impl.setCacheDimensions(n);
        std::memset(chunkData.heightMap->data, 0, static_cast<size_t>(n) * n * sizeof(float));
        for (int i = 0; i < n * n; ++i) { chunkData.colorMap->data[i].r = chunkData.colorMap->data[i].g = chunkData.colorMap->data[i].b = 0xff; }   // PackedRgb::solidWhite
        std::memset(chunkData.shaderMap->data, 0, static_cast<size_t>(n) * n * sizeof(ShaderInfo));                                    // default Info
        std::memset(chunkData.floraStaticCollidableMap->data, 0, static_cast<size_t>(n) * n * sizeof(FloraInfo));
        std::memset(chunkData.floraStaticNonCollidableMap->data, 0, static_cast<size_t>(n) * n * sizeof(FloraInfo));
        std::memset(chunkData.floraDynamicNearMap->data, 0, static_cast<size_t>(n) * n * sizeof(FloraInfo));
        std::memset(chunkData.floraDynamicFarMap->data, 0, static_cast<size_t>(n) * n * sizeof(FloraInfo));
        std::memset(chunkData.environmentMap->data, 0, static_cast<size_t>(n) * n * sizeof(EnvironmentInfo));
        std::memset(chunkData.excludeMap->data, 0, static_cast<size_t>(n) * n);
        std::memset(chunkData.passableMap->data, 1, static_cast<size_t>(n) * n);
        // legacy random seed: -(int)ftol(x*x - 0.5*x + z*z - 1.5*z)
        const X sx = C(chunkData.startX), sz = C(chunkData.startZ);
        const X hash = (sx * sx - sx * C(0.5f)) + (sz * sz - sz * C(1.5f));
        chunkData.legacyRandomGenerator.setSeed(static_cast<uint32_t>(static_cast<int>(hash)));
        affect();
    }
};

} // namespace

// ======================================================================================================================================
ChunkGenerator::ChunkGenerator(const Terrain &terrain, FpPrecision precision, TerrainFileReader reader)
    : impl_(new Impl(terrain, precision, std::move(reader)))
{
    impl_->init();
}

ChunkGenerator::~ChunkGenerator() {}

bool ChunkGenerator::affectPole(const Affector &affector, float worldX, float worldZ, int x, int z, float amount, GeneratorChunkData &chunkData) const
{
    struct Find
    {
        static const RtAffector *run(const RtLayer &l, const Affector &a)
        {
            for (const RtAffector &r : l.affectors) if (r.a == &a) return &r;
            for (const RtLayer &c : l.sub) if (const RtAffector *f = run(c, a)) return f;
            return nullptr;
        }
    };
    const RtAffector *ra = nullptr;
    for (const RtLayer &l : impl_->top) if ((ra = Find::run(l, affector)) != nullptr) break;
    if (!ra) return false;
    PrecisionGuard guard(impl_->prec);
    if (impl_->prec == FpPrecision::PC24) Gen<float>(*impl_, chunkData).affect(*ra, worldX, worldZ, x, z, amount);
    else Gen<double>(*impl_, chunkData).affect(*ra, worldX, worldZ, x, z, amount);
    return true;
}

bool ChunkGenerator::filterPole(const Filter &filter, float worldX, float worldZ, int x, int z, GeneratorChunkData &chunkData, double *result) const
{
    struct Find
    {
        static bool run(const RtLayer &l, const Filter &f, const RtLayer **layer, const RtFilter **out)
        {
            for (const RtFilter &r : l.filters)
                if (r.f == &f)
                {
                    *layer = &l;
                    *out = &r;
                    return true;
                }
            for (const RtLayer &c : l.sub) if (run(c, f, layer, out)) return true;
            return false;
        }
    };
    const RtLayer *layer = nullptr;
    const RtFilter *rf = nullptr;
    for (const RtLayer &l : impl_->top) if (Find::run(l, filter, &layer, &rf)) break;
    if (!rf) return false;
    PrecisionGuard guard(impl_->prec);
    if (impl_->prec == FpPrecision::PC24) *result = static_cast<double>(Gen<float>(*impl_, chunkData).filterWithin(*rf, *layer, worldX, worldZ, x, z));
    else *result = Gen<double>(*impl_, chunkData).filterWithin(*rf, *layer, worldX, worldZ, x, z);
    return true;
}

void ChunkGenerator::addLayer(Layer *layer)
{
    Impl::RuntimeLayer entry;
    entry.layer = layer;
    entry.rt.l = layer;                         // the counts stay zero until prepare()
    impl_->runtime.push_back(entry);
}

bool ChunkGenerator::removeLayer(const Layer *layer)
{
    for (std::vector<Impl::RuntimeLayer>::iterator it = impl_->runtime.begin(); it != impl_->runtime.end(); ++it)
        if (it->layer == layer)
        {
            impl_->runtime.erase(it);
            return true;
        }
    return false;
}

void ChunkGenerator::prepare()
{
    Impl &impl = *impl_;
    impl.groupsPrepared = false;                                                          // +0x60 := 0
    for (RtLayer &l : impl.top)
        if (l.l->hdr.active) Impl::calculateExtent(l);
    for (Impl::RuntimeLayer &rl : impl.runtime)
        if (rl.layer->hdr.active) rl.layer->calculateExtent();
    for (Impl::RuntimeLayer &rl : impl.runtime)                                           // Layer::prepare of every active layer
        if (rl.layer->hdr.active)
        {
            rl.rt = impl.buildLayer(*rl.layer);
            Impl::copyExtents(rl.rt, *rl.layer);
        }
}

size_t ChunkGenerator::getNumberOfRuntimeLayers() const { return impl_->runtime.size(); }

void ChunkGenerator::clearRuntimeLayers() { impl_->runtime.clear(); }

const std::vector<std::string> &ChunkGenerator::missingAssets() const { return impl_->missing; }
const std::vector<std::string> &ChunkGenerator::unimplemented() const { return impl_->unimpl; }

PackedRgb ChunkGenerator::computeColor(FpPrecision precision, const PackedRgb &base, const PackedRgb &color, int operation, float amount)
{
    PrecisionGuard guard(precision);
    return precision == FpPrecision::PC24 ? Gen<float>::computeColor(base, color, operation, amount) : Gen<double>::computeColor(base, color, operation, amount);
}

float ChunkGenerator::generateHeightExpensive(float worldX, float worldZ) const
{
    // ProceduralTerrainAppearance::generateHeight_expensive(position): the appearance keeps pad = +0x58 = 3
    // upperPad = +0x5c = 2 and a small CreateChunkBuffer of pad * 2 + 2 = 8 poles at +0x100; the template's tile width (+0x94) is
    // chunkWidth / tilesPerChunk. The chunk data starts pad half-tiles before the position (x and z), y = 0.
    const TerrainHeader &h = impl_->t.header();
    PrecisionGuard guard(impl_->prec);
    const int pad = 3;
    const int n = pad * 2 + 2;
    if (!impl_->groupsPrepared) impl_->setCacheDimensions((pad + h.tilesPerChunk) * 2);       // appearance constructor

    const float tileWidth = h.chunkWidth / static_cast<float>(h.tilesPerChunk);
    const float dist = static_cast<float>(static_cast<double>(tileWidth) * 0.5);
    const float off = static_cast<float>(pad) * dist;
    std::vector<float> height(static_cast<size_t>(n) * n);
    std::vector<PackedRgb> color(static_cast<size_t>(n) * n);
    std::vector<ShaderInfo> shader(static_cast<size_t>(n) * n);
    std::vector<FloraInfo> f0(static_cast<size_t>(n) * n), f1(f0), f2(f0), f3(f0);
    std::vector<EnvironmentInfo> env(static_cast<size_t>(n) * n);
    std::vector<Vec3f> pos(static_cast<size_t>(n) * n), nrm(static_cast<size_t>(n) * n);
    std::vector<uint8_t> excl(static_cast<size_t>(n) * n), pass(static_cast<size_t>(n) * n);
    Array2d<float> mH = {n, n, height.data()};
    Array2d<PackedRgb> mC = {n, n, color.data()};
    Array2d<ShaderInfo> mS = {n, n, shader.data()};
    Array2d<FloraInfo> mF0 = {n, n, f0.data()}, mF1 = {n, n, f1.data()}, mF2 = {n, n, f2.data()}, mF3 = {n, n, f3.data()};
    Array2d<EnvironmentInfo> mE = {n, n, env.data()};
    Array2d<Vec3f> mP = {n, n, pos.data()}, mN = {n, n, nrm.data()};
    Array2d<uint8_t> mX = {n, n, excl.data()}, mPa = {n, n, pass.data()};
    // zero-initialised storage: GeneratorChunkData's embedded RandomGenerator default constructor would seed from the global Random
    std::unique_ptr<GeneratorChunkData, void (*)(void *)> storage(static_cast<GeneratorChunkData *>(std::calloc(1, sizeof(GeneratorChunkData))), std::free);
    GeneratorChunkData &chunkData = *storage;
    chunkData.numberOfPoles = n;
    chunkData.distanceBetweenPoles = dist;
    chunkData.upperPad = 2;
    chunkData.startX = worldX - off;
    chunkData.startY = 0.0f;
    chunkData.startZ = worldZ - off;
    chunkData.heightMap = &mH;
    chunkData.colorMap = &mC;
    chunkData.shaderMap = &mS;
    chunkData.floraStaticCollidableMap = &mF0;
    chunkData.floraStaticNonCollidableMap = &mF1;
    chunkData.floraDynamicNearMap = &mF2;
    chunkData.floraDynamicFarMap = &mF3;
    chunkData.environmentMap = &mE;
    chunkData.vertexPositionMap = &mP;
    chunkData.vertexNormalMap = &mN;
    chunkData.excludeMap = &mX;
    chunkData.passableMap = &mPa;
    if (impl_->prec == FpPrecision::PC24) Gen<float>(*impl_, chunkData).generate();
    else Gen<double>(*impl_, chunkData).generate();
    return height[static_cast<size_t>(n) * pad + pad];          // heightMap[(width + 1) * pad]
}

void ChunkGenerator::setDebugTopLayerLimit(int n) const { impl_->debugTopLimit = n; }
void ChunkGenerator::setDebugLayerLimits(int topIndex, int affectors, int children) const
{
    impl_->debugLayer = (topIndex >= 0 && topIndex < static_cast<int>(impl_->top.size())) ? impl_->top[static_cast<size_t>(topIndex)].l : nullptr;
    impl_->debugAffLimit = affectors;
    impl_->debugChildLimit = children;
}

void ChunkGenerator::generateChunk(GeneratorChunkData &chunkData) const
{
    PrecisionGuard guard(impl_->prec);
    if (impl_->prec == FpPrecision::PC24) Gen<float>(*impl_, chunkData).generate();
    else Gen<double>(*impl_, chunkData).generate();
}

}} // namespace swg::terrain
