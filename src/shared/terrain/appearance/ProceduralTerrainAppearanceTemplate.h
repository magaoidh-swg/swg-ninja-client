// ProceduralTerrainAppearanceTemplate.h -- the shared description of a procedural terrain ("terrain/<planet>.trn", FORM PTAT / MPTA version 0013 / 0014).
//
#ifndef SWG_SHARED_TERRAIN_APPEARANCE_PROCEDURALTERRAINAPPEARANCETEMPLATE_H
#define SWG_SHARED_TERRAIN_APPEARANCE_PROCEDURALTERRAINAPPEARANCETEMPLATE_H

#include "AppearanceTemplate.h"
#include "ChunkData.h"
#include "ChunkGenerator.h"
#include "Terrain.h"
#include "Vector.h"
#include "Vector2d.h"

#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

class Iff;
class ObjectTemplate;
class Rectangle2d;

// ShaderGroup (generator +0x00): the part of it the appearance uses.  getFamilySurfaceProperties(familyId) = index lookup by family id,
// then the family's preloaded ObjectTemplate pointer (family +0x18).
class TerrainShaderGroup
{
public:
    explicit TerrainShaderGroup(const swg::terrain::Terrain &terrain) : m_terrain(&terrain) {}
    // The family record, nullptr for an id the file does not define (the original indexes with -1 in that case).
    const swg::terrain::ShaderFamily *findFamily(int familyId) const;
    // Name of the surface properties object template of the family ("" when it has none).
    const char *getFamilySurfacePropertiesName(int familyId) const;
    // Hook that turns a surface properties template name into the ObjectTemplate (the original preloads it when the shader group is loaded: ObjectTemplateList::fetch).
    typedef const ObjectTemplate *(*FetchObjectTemplateFunction)(const char *name);
    static void setFetchObjectTemplateFunction(FetchObjectTemplateFunction function);
    static FetchObjectTemplateFunction getFetchObjectTemplateFunction();   // reconstruction addition (tests)
    // nullptr when the family is unknown or the hook is not set / finds nothing
    const ObjectTemplate *getFamilySurfaceProperties(int familyId) const;

private:
    const swg::terrain::Terrain *m_terrain;
};

// FloraGroup (generator +0x10).  getFamilyFloats(familyId) = family byte +0x10; createFlora(Info) = the family child chosen by the info's child
// choice, or the zero record when the family is unknown or has no children.
class TerrainFloraGroup
{
public:
    explicit TerrainFloraGroup(const swg::terrain::Terrain &terrain) : m_terrain(&terrain) {}
    const swg::terrain::FloraFamily *findFamily(int familyId) const;
    bool getFamilyFloats(int familyId) const;
    const swg::terrain::FloraChild &createFlora(const swg::terrain::FloraInfo &info) const;
    // FloraGroup::Info::getChildChoice = (float)byte * (1/255), rounded as the x87 does
    static float getChildChoice(const swg::terrain::FloraInfo &info);
    // index of the child whose cumulative weight covers weightSum * childChoice (0 when none does)
    static int chooseChild(const swg::terrain::FloraFamily &family, float childChoice);
    static const swg::terrain::FloraChild &getNoFlora();

private:
    const swg::terrain::Terrain *m_terrain;
};

// RadialGroup (generator +0x20).  createRadial(Info) = the family child chosen by the info's child choice (the same running weight walk as
// the flora group's), or the zero record when the family is unknown or has no children.
class TerrainRadialGroup
{
public:
    explicit TerrainRadialGroup(const swg::terrain::Terrain &terrain) : m_terrain(&terrain) {}
    const swg::terrain::RadialFamily *findFamily(int familyId) const;
    const swg::terrain::RadialChild &createRadial(const swg::terrain::FloraInfo &info) const;
    static float getChildChoice(const swg::terrain::FloraInfo &info);
    static int chooseChild(const swg::terrain::RadialFamily &family, float childChoice);
    static const swg::terrain::RadialChild &getNoRadial();

private:
    const swg::terrain::Terrain *m_terrain;
};

// BakedTerrain query subset: bit maps of "this chunk has water / steep slope" cells, indexed from the corner of the map.
class TerrainBakedMaps
{
public:
    TerrainBakedMaps() : m_baked(nullptr) {}
    explicit TerrainBakedMaps(const swg::terrain::BakedTerrain &baked) : m_baked(&baked) {}
    bool isLoaded() const { return m_baked != nullptr; }

    bool isWater(int chunkX, int chunkZ) const;
    bool isSlope(int chunkX, int chunkZ) const;
    bool isWater(const Vector2d &position) const;           // the position is a Vector2d: x, z
    bool isSlope(const Vector2d &position) const;
    bool isWater(const Rectangle2d &rectangle) const;
    bool isSlope(const Rectangle2d &rectangle) const;

    // floor(value / chunkWidth) with the original's quirk for negative exact multiples (ceil(q) - 1)
    int cellX(const Vector2d &position) const;
    int cellZ(const Vector2d &position) const;
    void findCell(const Vector2d &position, int &x, int &z) const;
    bool testBit(const std::vector<uint8_t> &map, int x, int z) const;

private:
    int cellOffset() const;
    int cellIndex(float value) const;
    bool testRectangle(const std::vector<uint8_t> &map, const float *rectangle) const;
    const swg::terrain::BakedTerrain *m_baked;
};

class ProceduralTerrainAppearanceTemplate : public AppearanceTemplate
{
public:
    // Creates a template from the image of a .trn file.  Returns nullptr (and the error text) when the file does not parse as PTAT / MPTA 0013 / 0014.
    static ProceduralTerrainAppearanceTemplate *create(const char *name, const std::vector<uint8_t> &fileImage, std::string *error = nullptr);

    ProceduralTerrainAppearanceTemplate(const char *name, const std::vector<uint8_t> &fileImage);
    virtual ~ProceduralTerrainAppearanceTemplate();

    // false when the form was not MPTA / PTAT or the load failed; the getters then return the constructor's defaults
    bool isTerrainLoaded() const { return m_loaded; }

    // ---- field getters (all trivial members) ----
    const char *getTerrainName() const { return m_terrainName.c_str(); }
    float getMapWidthInMeters() const { return m_mapWidthInMeters; }
    float getChunkWidthInMeters() const { return m_chunkWidthInMeters; }
    int getNumberOfTilesPerChunk() const { return m_numberOfTilesPerChunk; }
    bool getUseGlobalWaterTable() const { return m_useGlobalWaterTable; }
    float getGlobalWaterTableHeight() const { return m_globalWaterTableHeight; }
    const char *getGlobalWaterTableShader() const { return m_globalWaterTableShader.c_str(); }
    float getGlobalWaterTableShaderSize() const { return m_globalWaterTableShaderSize; }
    // the flora tiers; the member order is the file order
    struct FloraTier
    {
        float minimumDistance;
        float maximumDistance;
        float tileSize;
        float tileBorder;
        int seed;
    };
    const FloraTier &getStaticCollidableFloraTier() const { return m_floraTier[0]; }        // +0x44
    const FloraTier &getStaticNonCollidableFloraTier() const { return m_floraTier[1]; }     // +0x58
    const FloraTier &getDynamicNearFloraTier() const { return m_floraTier[2]; }             // +0x6c
    const FloraTier &getDynamicFarFloraTier() const { return m_floraTier[3]; }              // +0x80
    float getTileWidthInMeters() const { return m_tileWidthInMeters; }
    float getEnvironmentCycleTime() const { return m_environmentCycleTime; }

    // The generator-side objects (getTerrainGenerator, getBakedTerrain)
    const swg::terrain::Terrain &getTerrain() const { return *m_terrain; }
    const swg::terrain::ChunkGenerator &getGenerator() const { return *m_generator; }
    // the generator's layer array is changed at run time (addLayer / removeLayer / prepare of the terrain modification layers; the template itself is shared and const)
    swg::terrain::ChunkGenerator &getGeneratorForModification() const { return *m_generator; }
    const TerrainShaderGroup &getShaderGroup() const { return m_shaderGroup; }            // generator +0x00
    const TerrainFloraGroup &getFloraGroup() const { return m_floraGroup; }               // generator +0x10
    const TerrainRadialGroup &getRadialGroup() const { return m_radialGroup; }            // generator +0x20
    const TerrainBakedMaps &getBakedTerrain() const { return m_bakedMaps; }
    bool hasBakedTerrain() const { return m_bakedMaps.isLoaded(); }

    // the highest water table over the local water boundaries that contain the position and the global one.  false when there is none.
    bool getWaterHeight(const Vector &position, float &height) const;

    // Seam (the original has no such function): the file access of the generator's images.  While TerrainGenerator::load runs, the original reads
    // the colour ramp image of every AffectorColorRampHeight / AffectorColorRampFractal (their ::load) and the image of every bitmap family (BitmapGroup::load) through
    // Image::load and the global TreeFile.  This reconstruction keeps the TreeFile out of the library: the reader set here is handed to the ChunkGenerator
    // of every template loaded afterwards.  Without one the generator has no images: the ramp affectors leave the colour map white and a bitmap filter passes everywhere
    // in its layer (no mask); the HUD radar of SwgClient, which draws the chunks' colour maps, is then a flat white disc.  SwgClient binds it to its TreeFile
    // (ClientMain).
    static void setImageFileReader(const swg::terrain::TerrainFileReader &reader);
    static const swg::terrain::TerrainFileReader &getImageFileReader();
    // the images the generator of this template could not read (empty with a complete install; the original would have stopped on the first one)
    const std::vector<std::string> &getMissingImages() const;

    // the list of (boundary, water height) of the active polygon / rectangle boundaries with a local water table
    typedef std::pair<const swg::terrain::Boundary *, float> WaterBoundary;
    const std::vector<WaterBoundary> &getWaterBoundaries() const { return m_waterBoundaries; }

private:
    void load(const std::vector<uint8_t> &image);
    void collectWaterBoundaries(const swg::terrain::Layer &layer);
    void prepareWaterBoundaries();

    ProceduralTerrainAppearanceTemplate(const ProceduralTerrainAppearanceTemplate &);
    ProceduralTerrainAppearanceTemplate &operator=(const ProceduralTerrainAppearanceTemplate &);

    std::string m_loadError;
    bool m_loaded;
    std::string m_terrainName;
    float m_mapWidthInMeters;
    float m_chunkWidthInMeters;
    int m_numberOfTilesPerChunk;
    bool m_useGlobalWaterTable;
    float m_globalWaterTableHeight;
    std::string m_globalWaterTableShader;
    float m_globalWaterTableShaderSize;
    float m_environmentCycleTime;
    FloraTier m_floraTier[4];
    float m_tileWidthInMeters;
    std::unique_ptr<swg::terrain::Terrain> m_terrain;
    std::unique_ptr<swg::terrain::ChunkGenerator> m_generator;
    TerrainShaderGroup m_shaderGroup;
    TerrainFloraGroup m_floraGroup;
    TerrainRadialGroup m_radialGroup;
    TerrainBakedMaps m_bakedMaps;
    std::vector<WaterBoundary> m_waterBoundaries;
};

#endif
