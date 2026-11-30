// ChunkGenerator.h -- the terrain generator's chunk path: TerrainGenerator::generateChunk and everything it runs per pole.
//
// Arithmetic: the original keeps intermediates in x87 registers and rounds to float only where it stores. `ChunkGenerator` is
// instantiated for the two x87 precision-control settings the project cares about: PC_53 (double intermediates, project convention
// of the differential tests) and PC_24 (what the retail client really runs: every operation rounds to float).
#ifndef SWG_SHARED_TERRAIN_CHUNKGENERATOR_H
#define SWG_SHARED_TERRAIN_CHUNKGENERATOR_H

#include "ChunkData.h"
#include "Terrain.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace swg { namespace terrain {

// Source of the .tga images the colour ramp affectors (ACRH/ACRF) and the bitmap filter (FBIT) load by name (original: Image::load
// through the TreeFile). Returns false when the file does not exist.
typedef std::function<bool(const std::string &name, std::vector<uint8_t> &bytes)> TerrainFileReader;

// Decoded TGA image as the original Image class holds it after TargaFormat: the file's rows reversed (the file is lower-left
// origin, so memory row 0 is the TOP row of the picture), pixel memory order B,G,R (24 bit, Image pixel format 1), B,G,R,A (32 bit,
// format 0) or one gray byte (8 bit, format 6). getPixel.
struct TerrainImage
{
    int width = 0, height = 0, bytesPerPixel = 0, pitch = 0, format = 0;   // format as returned by Image::getPixelFormat (1 = BGR, 6 = 8 bit)
    std::vector<uint8_t> data;
    static bool loadTga(const std::vector<uint8_t> &file, TerrainImage &out, std::string *error = nullptr);
    PackedRgb getPixel(int x, int y) const;                                // default colour when out of range
};

enum class FpPrecision { PC24, PC53 };

class ChunkGenerator
{
public:
    // `reader` may be empty: ramps/bitmaps then count as missing (the original would fail on them, see missingAssets()).
    ChunkGenerator(const Terrain &terrain, FpPrecision precision, TerrainFileReader reader = TerrainFileReader());
    ~ChunkGenerator();
    ChunkGenerator(const ChunkGenerator &) = delete;
    ChunkGenerator &operator=(const ChunkGenerator &) = delete;

    // TerrainGenerator::generateChunk. The structure's maps must be allocated (numberOfPoles x numberOfPoles). The group pointers
    // (+0x48..+0x5c) are not used: the groups are the Terrain's.
    void generateChunk(GeneratorChunkData &chunkData) const;

    // Applies ONE affector of the file's layer tree to pole (x, z) of `chunkData` exactly as Layer::affect does for an active affector
    // `amount` is fuzzy * previous amount. Used by the differential tests to compare single affector virtuals against the original.
    // Returns false when `affector` is not part of the generator's terrain.
    bool affectPole(const Affector &affector, float worldX, float worldZ, int x, int z, float amount, GeneratorChunkData &chunkData) const;

    // Evaluates ONE filter of the file's layer tree at pole (x, z) of `chunkData` as the filter's isWithin virtual (called by
    // Layer::affect) does, before the feather function: the raw register result at the generator's precision. Differential tests
    // only. Returns false when `filter` is not part of the generator's terrain.
    bool filterPole(const Filter &filter, float worldX, float worldZ, int x, int z, GeneratorChunkData &chunkData, double *result) const;

    // ---- run time layers (the terrain modification layers of the objects, ProceduralTerrainAppearance::addLayer / removeLayer / prepareGenerator) -------------------------
    // TerrainGenerator::addLayer: the layer is appended to the layer array (after the file's own layers).  It is the caller's object and has to stay alive until removeLayer.
    // A layer that was added but not prepared yet takes no part in generateChunk: its active counts (Layer +0x40 .. +0x4c, made by Layer::prepare) are still zero and
    // Layer::affect returns at once -- which is why the first generateHeight_expensive of ClientObjectTerrainModificationNotification::updateTerrain sees the ground
    // without the layer's own flattening.
    void addLayer(Layer *layer);
    // TerrainGenerator::removeLayer(layer, false): the first matching entry leaves the array.  (The original also drops the LAST layer of the array when the layer is not in it
    // that case is a bug of the original and not reproduced: the generator stays as it is.)  Returns whether the layer was found.
    bool removeLayer(const Layer *layer);
    // TerrainGenerator::prepare: the "groups prepared" flag is cleared (generateChunk sizes its fractal caches again), the extent of every active layer is calculated
    // and Layer::prepare counts the active items of every active layer
    void prepare();
    size_t getNumberOfRuntimeLayers() const;
    // Reconstruction teardown step (no address): every run time layer leaves the array without being touched (only the pointers go).  ~ProceduralTerrainAppearance calls it
    // for the layers it added: the reconstruction's ~GroundScene takes the terrain down BEFORE ClientWorld::remove takes the objects that own the layers out of the world, so the
    // notification's removeFromWorld no longer reaches the generator, and the template (shared, kept by the timed template cache) must not keep pointers to layers that die with
    // their objects.
    void clearRuntimeLayers();

    // ProceduralTerrainAppearance::generateHeight_expensive(position): runs generateChunk on the appearance's 8 x 8 pole scratch chunk
    // (pad 3, upperPad 2, spacing = tile width / 2) positioned so that pole (3,3) lies on the position, and returns that pole's height.
    float generateHeightExpensive(float worldX, float worldZ) const;

    // computeColor(out, base, color, operation, amount) on its own (differential tests).
    static PackedRgb computeColor(FpPrecision precision, const PackedRgb &base, const PackedRgb &color, int operation, float amount);

    // Diagnostics for the differential tests: run only the first N top-level layers (counting every entry of the top-level array, as the
    // original's layer count at TerrainGenerator +0x50 does); -1 = all.
    void setDebugTopLayerLimit(int n) const;
    // Same, for one top-level layer: only its first `affectors` affector entries and first `children` sub-layers run (-1 = all; topIndex -1 = off).
    void setDebugLayerLimits(int topIndex, int affectors, int children) const;

    // File names of ramp / bitmap images that could not be loaded.
    const std::vector<std::string> &missingAssets() const;
    // Names of the affector / filter kinds met in active layers that the generator does not implement.  Every kind is implemented, so the list is always empty.
    const std::vector<std::string> &unimplemented() const;

    struct Impl;      // implementation detail (public so the per-precision templates in the .cpp can name it)

private:
    std::unique_ptr<Impl> impl_;
};

}} // namespace swg::terrain

#endif
