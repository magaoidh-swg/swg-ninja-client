// Terrain.h -- SWG procedural terrain (.trn, FORM PTAT) data model, parser and height generator.
//
// A .trn is a layer tree (TGEN/LYRS/LAYR*) of boundaries, filters and affectors plus family groups (shader, flora, radial,
// environment, fractal, bitmap). The height at (x,z) is produced by running every active layer in order against a running
// height value (starting at 0); see TerrainHeight.cpp.
#ifndef SWG_SHARED_TERRAIN_TERRAIN_H
#define SWG_SHARED_TERRAIN_TERRAIN_H

#include "MultiFractal.h"
#include "Tag.h"
#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace swg { namespace terrain {

struct Vec2 { float x = 0, z = 0; };
struct Vec3 { float x = 0, y = 0, z = 0; };
struct Rect2
{
    float x0 = 0, z0 = 0, x1 = 0, z1 = 0;
    bool contains(float x, float z) const
    {
        return x >= x0 && x <= x1 && z >= z0 && z <= z1;
    }
};

enum Operation { OP_replace = 0, OP_add = 1, OP_subtract = 2, OP_multiply = 3 };       // TerrainGeneratorOperation
enum FeatherFunction { FF_linear = 0, FF_easeIn = 1, FF_easeOut = 2, FF_easeInOut = 3 };   // TerrainGeneratorFeatherFunction

// ---- family groups -------------------------------------------------------------------------------------------------
struct ShaderChild
{
    std::string shader;
    float weight = 0;
};
struct ShaderFamily
{
    int id = 0;
    std::string name, surfaceProperties;
    uint8_t rgb[3] = {};
    float shaderSize = 0, featherClamp = 0;
    std::vector<ShaderChild> children;
};
struct FloraChild
{
    std::string appearance;
    float weight = 0;
    bool sway = false;
    float displacement = 0, period = 0;
    bool alignToTerrain = false, scale = false;
    float minScale = 0, maxScale = 0;
};
struct FloraFamily
{
    int id = 0;
    std::string name;
    uint8_t rgb[3] = {};
    float density = 0;
    bool floats = false;
    std::vector<FloraChild> children;
};
struct RadialChild
{
    std::string shader;
    float weight = 0, distance = 0, width = 0, height = 0;
    bool sway = false;
    float displacement = 0, period = 0;
    bool alignToTerrain = false, createPlus = false;
};
struct RadialFamily
{
    int id = 0;
    std::string name;
    uint8_t rgb[3] = {};
    float density = 0;
    std::vector<RadialChild> children;
};
struct EnvironmentFamily
{
    int id = 0;
    std::string name;
    uint8_t rgb[3] = {};
    float featherClamp = 0;
};
struct BitmapFamily
{
    int id = 0;
    std::string name, file;
};
struct FractalFamily
{
    int id = 0;
    std::string name;
    MultiFractal fractal;
};

// ---- layer items ---------------------------------------------------------------------------------------------------
struct ItemHeader
{
    bool active = false;
    std::string name;
    uint32_t version = 0;
};

// The 2D transform BoundaryRectangle keeps at +0x40 .. +0x54 once a terrain modification layer moved or turned it: m00 m01 tx / m10 m11 ty.  A point (x, z) of the world is
// taken into the rectangle's own frame: dx = x - tx, dz = z - ty, local = (dx * m00 + dz * m10, dz * m11 + dx * m01).
struct Transform2d { float m00 = 1, m01 = 0, tx = 0, m10 = 0, m11 = 1, ty = 0; };

struct Boundary
{
    enum Kind { Circle, Rectangle, Polygon, Polyline } kind = Circle;
    Tag tag = 0;
    uint32_t version = 0;
    ItemHeader hdr;
    int featherFunction = 0;
    float featherDistance = 0;
    float cx = 0, cz = 0, radius = 0;                 // BCIR
    Rect2 rect;                                       // BREC (normalized), BPOL/BPLN extent
    Rect2 innerRect;                                  // BREC feather inner rectangle
    std::vector<Vec2> points;                         // BPOL / BPLN
    float width = 0;                                  // BPLN
    bool localWaterTable = false, localGlobalWaterTable = false;   // BREC/BPOL
    float waterHeight = 0, waterShaderSize = 0;
    std::string waterShader;
    int waterType = -1;
    float isWithin(float worldX, float worldZ) const; // 0..1 before the feather function
    // BoundaryRectangle +0x3c / +0x40: set by setCenter / setRotation, the rectangle is axis aligned (the file's own rect) until then
    bool rotated = false;
    Transform2d xform;

    // the mutators of the terrain modification layers (TerrainModificationHelper.cpp): the virtual slots of the original's boundary classes
    Vec2 getCenter() const;                           // slot +0x2c: the circle's centre / the rectangle's centre ((x1 - x0) * 0.5 + x0 ...)
    void moveBy(const Vec2 &delta);                   // slot +0x1c: the circle's centre / the rectangle (which prepares it again) moves; polygons: nothing
    void setCenter(const Vec2 &center);               // slot +0x30: circle: moveBy(center - getCenter); rectangle: rotated := true, transform translation := center; polygons: nothing
    void setRotation(float angle);                    // slot +0x34: rectangle: rotated := true, rotation matrix := identity turned by the angle; circle / polygons: nothing
    void expandExtent(float (&extent)[4]) const;      // slot +0x28: grows {minX, minZ, maxX, maxZ} by the boundary's extent
};

struct Filter
{
    enum Kind { Height, Fractal, Slope, Direction, Shader, Bitmap } kind = Height;
    Tag tag = 0;
    uint32_t version = 0;
    ItemHeader hdr;
    int featherFunction = 0;
    float featherDistance = 0;
    float low = 0, high = 0;                          // FHGT heights / FFRA limits / FSLP,FDIR degrees / FBIT limits
    // FFRA, FSHD, FBIT
    int familyId = 0;
    float scaleY = 1;
};

struct HeightData
{
    std::vector<std::vector<Vec3>> segments;
    bool present = false;
};

struct Affector
{
    enum Kind { HeightConstant, HeightFractal, HeightTerrace, ColorConstant, ColorRampHeight, ColorRampFractal, ShaderConstant,
                ShaderReplace, FloraStaticCollidable, FloraStaticNonCollidable, FloraDynamicNear, FloraDynamicFar, Exclude,
                Passable, Road, River, Environment } kind = HeightConstant;
    Tag tag = 0;
    uint32_t version = 0;
    ItemHeader hdr;
    int operation = 0;
    float height = 0;                                 // AHCN height, AHFR scaleY, AHTR step height, ACRH lowHeight
    float highHeight = 0;                             // ACRH
    float fraction = 0;                               // AHTR
    int familyId = 0, familyId2 = 0;                  // fractal/shader/flora/env family; ASRP dest; ARIV bank/bottom
    // flora affectors
    bool removeAll = false, densityOverride = false;
    float densityValue = 0;
    // ASCN/ASRP/AENV
    bool useFeatherClamp = false;
    float featherClamp = 0;
    uint8_t rgb[3] = {};                              // ACCN
    std::string image;                                // ACRH/ACRF
    // APAS
    bool passable = false;
    float passableThreshold = 0;
    // road / river (AffectorBoundaryPoly)
    std::vector<Vec2> points;
    float width = 0;
    int featherFunction = 0;
    float featherDistance = 0;
    int shaderFeatherFunction = 0;
    float shaderFeatherDistance = 0;
    float trenchDepth = 0, velocity = 0;
    bool hasLocalWaterTable = false;
    float waterDepth = 0, waterWidth = 0, waterShaderSize = 0;
    std::string waterShader;
    HeightData heightData;
    // derived
    Rect2 extent;
    std::vector<float> lengths, lengthTotals;
    std::shared_ptr<MultiFractal> riverFractal;
    bool affectsHeight() const { return kind == HeightConstant || kind == HeightFractal || kind == HeightTerrace || kind == Road || kind == River; }
};

struct Layer
{
    ItemHeader hdr;
    uint32_t version = 0;
    bool invertBoundaries = false, invertFilters = false, expanded = false;
    std::string notes;
    std::vector<Boundary> boundaries;
    std::vector<Filter> filters;
    std::vector<Affector> affectors;
    std::vector<std::unique_ptr<Layer>> children;
    // derived
    bool hasActiveBoundaries = false, hasActiveFilters = false, hasActiveAffectors = false, hasActiveLayers = false;
    bool affectsHeight = false;                       // own or descendant active height affector
    int depth = 0;
    // terrain modification layers: the extent the generator culls with (Layer +0x52 flag, +0x54 .. +0x60 rectangle) and the modification height (+0x64)
    bool useExtent = false;
    Rect2 extent;
    float modificationHeight = 0;
    void calculateExtent();                           // TerrainModificationHelper.cpp: active boundaries (not for inverted boundaries) and, recursively, the active sub layers
};

struct BakedTerrain
{
    uint32_t version = 0;
    float mapWidth = 0, chunkWidth = 0;
    int32_t width = 0, height = 0;
    std::vector<uint8_t> waterMap, slopeMap;
};

struct TerrainHeader
{
    uint32_t version = 0;                             // 13 or 14 (FORM 0013 / 0014 under PTAT)
    std::string name;
    float mapWidth = 0, chunkWidth = 0;
    int32_t tilesPerChunk = 0;
    bool useGlobalWaterTable = false;
    float globalWaterTableHeight = 0, globalWaterTableShaderSize = 0;
    std::string globalWaterTableShader;
    float environmentCycleTime = 0;
    struct FloraTier
    {
        float minDist = 0, maxDist = 0, tileSize = 0, tileBorder = 0;
        uint32_t seed = 0;
    };
    FloraTier collidable, nonCollidable, radialNear, radialFar;
};

// ---- parse report --------------------------------------------------------------------------------------------------
struct ParseReport
{
    std::vector<std::string> errors;                  // structural failures (parse aborted)
    std::vector<std::string> unknown;                 // unrecognized layer items (skipped): the client would not know them either
    std::vector<std::string> tolerated;               // bytes/children left unread inside a recognized chunk/form; the 2005 client's
                                                      // exitChunk/exitForm skip them silently
    std::map<std::string, int> seen;                  // census of every form/chunk kind the parser recognized, "NAME" or "NAME/VERSION" -> count
    std::vector<std::string> notInOriginalExe;        // form versions (e.g. BREC/0004) the 2005 executable's loaders reject with Fatal: such files cannot be loaded by the original
    std::vector<std::string> defects;                 // inconsistent data a tolerant reader works around (count larger than the chunk holds, missing chunk)
    bool ok() const { return errors.empty() && unknown.empty(); }        // tolerated leftovers do not make a file "not ok" 
};

// Unimplemented-feature flags that getHeight() can raise (no fake results: the value is still the best-effort partial one,
// but the flag tells the caller a height-affecting layer relied on an unimplemented input).
enum HeightFlags : uint32_t
{
    HF_none = 0,
    HF_slopeFilter = 1u << 0,       // FSLP in a height-affecting layer: needs chunk vertex normals
    HF_directionFilter = 1u << 1,   // FDIR
    HF_shaderFilter = 1u << 2,      // FSHD: needs the shader map produced by shader affectors
    HF_bitmapFilter = 1u << 3,      // FBIT: needs the TGA bitmap
    HF_missingFractal = 1u << 4,    // family id not found in MGRP
    HF_missingRoadHeights = 1u << 5 // road/river without baked height data
};

// versions 0000 and 0001: reads `formImage`, an IFF file whose root is a FORM MFRC, into `out`.  False (and an entry in report.errors) for another version or
// a structure the reader cannot follow.  The terrain files reach the same reader through their fractal group.
bool loadMultiFractal(const std::vector<uint8_t> &formImage, MultiFractal &out, ParseReport &report);

class Terrain
{
public:
    // Parses a complete .trn file image. Returns false on structural failure; report lists everything.
    bool load(const std::vector<uint8_t> &data, ParseReport &report);
    // TerrainModificationHelper::importLayer: a .lay file image is the five family groups (shader, flora, radial, environment, fractal -- loaded and thrown away
    // the layer's affectors name the families of the terrain they are added to) followed by one LAYR form.  Returns null on a structural failure (see the report).
    static std::unique_ptr<Layer> importLayer(const std::vector<uint8_t> &data, ParseReport &report);
    bool isSpaceStub() const { return space_; }       // FORM STAT (space_*.trn): no ground terrain

    // Terrain height at world (x,z) in metres, computed exactly (not interpolated over the 8-triangle tile mesh the
    // renderer/collision uses). `flags` (optional) receives HeightFlags.
    float getHeight(float x, float z, uint32_t *flags = nullptr) const;
    // Height of the 8-triangle-per-tile surface the client renders and collides with (tile = chunkWidth/tilesPerChunk, poles at half a tile;
    // vertex heights are getHeight() at the pole positions). This is what "standing on the ground" means in the client.
    float getHeightMesh(float x, float z, uint32_t *flags = nullptr) const;
    // Human-readable evaluation trace for (x,z): every layer that passes its boundaries/filters with its amount, and every height
    // affector with the running height before/after. Debugging aid.
    std::string traceHeight(float x, float z) const;
    // Water table height at (x,z) (global table or a local-water-table rectangle/polygon boundary). HYPOTHESIS-level.
    bool getWaterHeight(float x, float z, float &height) const;

    const TerrainHeader &header() const { return header_; }
    const std::vector<std::unique_ptr<Layer>> &layers() const { return layers_; }
    const std::map<int, FractalFamily> &fractals() const { return fractals_; }
    const std::vector<ShaderFamily> &shaders() const { return shaders_; }
    const std::vector<FloraFamily> &flora() const { return flora_; }
    const std::vector<RadialFamily> &radials() const { return radials_; }
    const std::vector<EnvironmentFamily> &environments() const { return environments_; }
    const std::vector<BitmapFamily> &bitmaps() const { return bitmaps_; }
    const BakedTerrain &baked() const { return baked_; }

    // Layer/affector census (post-load), used by tools and tests.
    struct Stats
    {
        int layers = 0, boundaries = 0, filters = 0, affectors = 0, heightLayers = 0;
        std::map<std::string, int> byTag;
    };
    Stats stats() const;

private:
    friend class TerrainLoader;
    friend struct HeightEval;
    bool space_ = false;
    TerrainHeader header_;
    std::vector<ShaderFamily> shaders_;
    std::vector<FloraFamily> flora_;
    std::vector<RadialFamily> radials_;
    std::vector<EnvironmentFamily> environments_;
    std::vector<BitmapFamily> bitmaps_;
    std::map<int, FractalFamily> fractals_;
    std::vector<std::unique_ptr<Layer>> layers_;
    BakedTerrain baked_;
};

}} // namespace swg::terrain

#endif
