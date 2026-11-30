// ProceduralTerrainAppearanceTemplate.cpp -- see ProceduralTerrainAppearanceTemplate.h.
#include "ProceduralTerrainAppearanceTemplate.h"

#include "Fatal.h"
#include "Rectangle2d.h"
#include "X87Precision.h"

#include <cfloat>
#include <cmath>
#include <cstring>

using swg::terrain::Boundary;
using swg::terrain::FloraChild;
using swg::terrain::FloraFamily;
using swg::terrain::FloraInfo;
using swg::terrain::Layer;
using swg::terrain::ShaderFamily;
using swg::terrain::Terrain;

namespace
{
    TerrainShaderGroup::FetchObjectTemplateFunction s_fetchObjectTemplate = nullptr;
    swg::terrain::TerrainFileReader s_imageFileReader;          // see setImageFileReader
    const std::vector<std::string> s_noMissingImages;
    const FloraChild s_noFlora = FloraChild();

    // The two boundary classes that can carry a local water table: LayerItem type 1 (rectangle, flag +0x58 / height +0x5c) and
    // type 2 (polygon, flag +0x38 / height +0x3c) -- see collectWaterBoundaries.
    const float kLowest = -3.4028235e+38f;     // the initial value of (-FLT_MAX)

    inline int roundTowardZero(double value) { return static_cast<int>(value); }    // _ftol
}

// =====================================================================================================================================
// TerrainShaderGroup / TerrainFloraGroup
// =====================================================================================================================================

const ShaderFamily *TerrainShaderGroup::findFamily(int familyId) const
{
    // linear scan of the family vector for the id, -1 when absent
    for (const ShaderFamily &family : m_terrain->shaders())
        if (family.id == familyId)
            return &family;
    return nullptr;
}

const char *TerrainShaderGroup::getFamilySurfacePropertiesName(int familyId) const
{
    const ShaderFamily *family = findFamily(familyId);
    return family ? family->surfaceProperties.c_str() : "";
}

void TerrainShaderGroup::setFetchObjectTemplateFunction(FetchObjectTemplateFunction function) { s_fetchObjectTemplate = function; }
TerrainShaderGroup::FetchObjectTemplateFunction TerrainShaderGroup::getFetchObjectTemplateFunction() { return s_fetchObjectTemplate; }

const ObjectTemplate *TerrainShaderGroup::getFamilySurfaceProperties(int familyId) const
{
    const ShaderFamily *family = findFamily(familyId);
    if (!family || family->surfaceProperties.empty() || !s_fetchObjectTemplate)
        return nullptr;
    return s_fetchObjectTemplate(family->surfaceProperties.c_str());
}

const FloraFamily *TerrainFloraGroup::findFamily(int familyId) const
{
    // linear scan of the family vector for the id, -1 when absent
    for (const FloraFamily &family : m_terrain->flora())
        if (family.id == familyId)
            return &family;
    return nullptr;
}

bool TerrainFloraGroup::getFamilyFloats(int familyId) const
{
    const FloraFamily *family = findFamily(familyId);
    return family ? family->floats : false;
}

// movzx byte; fild; fmul 1/255 (the float constant 0.003921569); the caller stores the result as a float
float TerrainFloraGroup::getChildChoice(const FloraInfo &info)
{
    const X87::Rounder rd;
    return static_cast<float>(rd(static_cast<double>(info.b) * static_cast<double>(0.003921569f)));
}

int TerrainFloraGroup::chooseChild(const FloraFamily &family, float childChoice)
{
    const X87::Rounder rd;
    const int count = static_cast<int>(family.children.size());
    double sum = 0.0;                                                    // fld 0.0
    for (int i = 0; i < count; ++i)
        sum = rd(sum + static_cast<double>(family.children[static_cast<size_t>(i)].weight));   // fadd [weight] (+4 in every 0x24 byte child)
    double remaining = rd(sum * static_cast<double>(childChoice));       // fmul [childChoice]
    for (int i = 0; i < count; ++i)
    {
        const double weight = static_cast<double>(family.children[static_cast<size_t>(i)].weight);
        if (remaining <= weight)                                          // fcom; test ah, 0x41; jnp -> C0 or C3 (unordered fails: both bits)
            return i;
        remaining = rd(remaining - weight);                              // fsub [weight]
    }
    return 0;
}

const FloraChild &TerrainFloraGroup::createFlora(const FloraInfo &info) const
{
    const float childChoice = getChildChoice(info);                      // fstp [ebp+8]
    const FloraFamily *family = findFamily(info.a);                     // returns byte +0 (family id), lookup
    if (family && !family->children.empty())                            // child count > 0
        return family->children[static_cast<size_t>(chooseChild(*family, childChoice))];   // child at index * 0x24
    return s_noFlora;
}

const FloraChild &TerrainFloraGroup::getNoFlora() { return s_noFlora; }

// =====================================================================================================================================
// TerrainRadialGroup
// =====================================================================================================================================

namespace
{
    const swg::terrain::RadialChild s_noRadial = swg::terrain::RadialChild();
}

// linear scan of the family list for the id
const swg::terrain::RadialFamily *TerrainRadialGroup::findFamily(int familyId) const
{
    for (const swg::terrain::RadialFamily &family : m_terrain->radials())
        if (family.id == familyId)
            return &family;
    return nullptr;
}

// movzx byte +1; fild; fmul 0.003921569
float TerrainRadialGroup::getChildChoice(const FloraInfo &info)
{
    const X87::Rounder rd;
    return static_cast<float>(rd(static_cast<double>(info.b) * static_cast<double>(0.003921569f)));
}

// the same running weight walk as TerrainFloraGroup::chooseChild
int TerrainRadialGroup::chooseChild(const swg::terrain::RadialFamily &family, float childChoice)
{
    const X87::Rounder rd;
    const int count = static_cast<int>(family.children.size());
    double sum = 0.0;
    for (int i = 0; i < count; ++i)
        sum = rd(sum + static_cast<double>(family.children[static_cast<size_t>(i)].weight));
    double remaining = rd(sum * static_cast<double>(childChoice));
    for (int i = 0; i < count; ++i)
    {
        const double weight = static_cast<double>(family.children[static_cast<size_t>(i)].weight);
        if (remaining <= weight)
            return i;
        remaining = rd(remaining - weight);
    }
    return 0;
}

const swg::terrain::RadialChild &TerrainRadialGroup::createRadial(const FloraInfo &info) const
{
    const float childChoice = getChildChoice(info);
    const swg::terrain::RadialFamily *family = findFamily(info.a);
    if (family && !family->children.empty())
        return family->children[static_cast<size_t>(chooseChild(*family, childChoice))];
    return s_noRadial;
}

const swg::terrain::RadialChild &TerrainRadialGroup::getNoRadial() { return s_noRadial; }

// =====================================================================================================================================
// TerrainBakedMaps
// =====================================================================================================================================

// the offset subtracted from every cell index: ftol(mapWidth / chunkWidth * -0.5)  (the constant is -0.5f)
int TerrainBakedMaps::cellOffset() const
{
    const X87::Rounder rd;
    const double ratio = rd(static_cast<double>(m_baked->mapWidth) / static_cast<double>(m_baked->chunkWidth));
    return roundTowardZero(rd(ratio * static_cast<double>(-0.5f)));
}

// core: for value < 0 ceil(value / chunkWidth) - 1, else floor(value / chunkWidth)
int TerrainBakedMaps::cellIndex(float value) const
{
    const X87::Rounder rd;
    const double quotient = rd(static_cast<double>(value) / static_cast<double>(m_baked->chunkWidth));    // fdiv, stored as a double
    const bool negative = value < 0.0f;
    const double integral = negative ? std::ceil(quotient) : std::floor(quotient);
    const int truncated = roundTowardZero(integral);
    return negative ? truncated - 1 : truncated;      // test ah, 5; jnp -> (value < 0, ordered) ? ecx - 1 : ecx
}

int TerrainBakedMaps::cellX(const Vector2d &position) const { return cellIndex(position.x); }
int TerrainBakedMaps::cellZ(const Vector2d &position) const { return cellIndex(position.y); }   // the second float of the Vector2d

void TerrainBakedMaps::findCell(const Vector2d &position, int &x, int &z) const
{
    x = cellX(position) - cellOffset();
    z = cellZ(position) - cellOffset();
}

// bit (x & 7) of byte [height row z * rowBytes + (x >> 3)]; false outside the map
bool TerrainBakedMaps::testBit(const std::vector<uint8_t> &map, int x, int z) const
{
    const int rowBytes = m_baked->width;
    const int byteIndex = x >> 3;
    if (byteIndex < 0 || byteIndex >= rowBytes || z < 0 || z >= m_baked->height)
        return false;
    const size_t offset = static_cast<size_t>(rowBytes) * static_cast<size_t>(z) + static_cast<size_t>(byteIndex);
    if (offset >= map.size())
        return false;
    return (map[offset] & (1u << (x & 7))) != 0;     // x & 7 (x is non-negative here)
}

bool TerrainBakedMaps::isWater(int chunkX, int chunkZ) const
{
    if (!m_baked || m_baked->waterMap.empty())
        return false;
    const int offset = cellOffset();
    return testBit(m_baked->waterMap, chunkX - offset, chunkZ - offset);
}

bool TerrainBakedMaps::isSlope(int chunkX, int chunkZ) const
{
    if (!m_baked || m_baked->slopeMap.empty())
        return false;
    const int offset = cellOffset();
    return testBit(m_baked->slopeMap, chunkX - offset, chunkZ - offset);
}

bool TerrainBakedMaps::isWater(const Vector2d &position) const
{
    if (!m_baked || m_baked->waterMap.empty())
        return false;
    int x, z;
    findCell(position, x, z);
    return testBit(m_baked->waterMap, x, z);
}

bool TerrainBakedMaps::isSlope(const Vector2d &position) const
{
    if (!m_baked || m_baked->slopeMap.empty())
        return false;
    int x, z;
    findCell(position, x, z);
    return testBit(m_baked->slopeMap, x, z);
}

// any set cell between the cells of the two corners (x0, z0) and (x1, z1), the corners ordered per axis
bool TerrainBakedMaps::testRectangle(const std::vector<uint8_t> &map, const float *rectangle) const
{
    if (map.empty())
        return false;
    int x0, z0, x1, z1;
    findCell(Vector2d(rectangle[0], rectangle[1]), x0, z0);
    findCell(Vector2d(rectangle[2], rectangle[3]), x1, z1);
    if (x0 > x1)
        std::swap(x0, x1);
    if (z0 > z1)
        std::swap(z0, z1);
    for (int z = z0; z <= z1; ++z)
        for (int x = x0; x <= x1; ++x)
            if (testBit(map, x, z))
                return true;
    return false;
}

// the rectangle is {x0, y0(z), x1, y1(z)}
bool TerrainBakedMaps::isWater(const Rectangle2d &rectangle) const
{
    if (!m_baked)
        return false;
    const float r[4] = { rectangle.x0, rectangle.y0, rectangle.x1, rectangle.y1 };
    return testRectangle(m_baked->waterMap, r);
}

bool TerrainBakedMaps::isSlope(const Rectangle2d &rectangle) const
{
    if (!m_baked)
        return false;
    const float r[4] = { rectangle.x0, rectangle.y0, rectangle.x1, rectangle.y1 };
    return testRectangle(m_baked->slopeMap, r);
}

// =====================================================================================================================================
// ProceduralTerrainAppearanceTemplate
// =====================================================================================================================================

ProceduralTerrainAppearanceTemplate *ProceduralTerrainAppearanceTemplate::create(const char *name, const std::vector<uint8_t> &fileImage, std::string *error)
{
    ProceduralTerrainAppearanceTemplate *created = new ProceduralTerrainAppearanceTemplate(name, fileImage);
    if (!created->isTerrainLoaded())
    {
        if (error)
            *error = created->m_loadError;
        delete created;
        return nullptr;
    }
    return created;
}

// AppearanceTemplate(name), every field zero except cycle time 0x44e10000 (1800.0f)... see below, then load and prepareWaterBoundaries
ProceduralTerrainAppearanceTemplate::ProceduralTerrainAppearanceTemplate(const char *name, const std::vector<uint8_t> &fileImage)
    : AppearanceTemplate(name),
      m_loaded(false),
      m_mapWidthInMeters(0.0f),
      m_chunkWidthInMeters(0.0f),
      m_numberOfTilesPerChunk(0),
      m_useGlobalWaterTable(false),
      m_globalWaterTableHeight(0.0f),
      m_globalWaterTableShaderSize(2.0f),        // *(this + 0x3c) = 0x40000000
      m_environmentCycleTime(1800.0f),           // *(this + 0x40) = 0x44e10000
      m_tileWidthInMeters(0.0f),
      m_terrain(new Terrain()),
      m_shaderGroup(*m_terrain),
      m_floraGroup(*m_terrain),
      m_radialGroup(*m_terrain)
{
    std::memset(m_floraTier, 0, sizeof(m_floraTier));
    load(fileImage);
    if (m_loaded)
        prepareWaterBoundaries();
}

// frees the name, the shader name, the generator, the baked terrain and the water list (all owned members here)
ProceduralTerrainAppearanceTemplate::~ProceduralTerrainAppearanceTemplate() {}

// version 0013 / version 0014: the header fields in file order, the TerrainGenerator and the BakedTerrain
void ProceduralTerrainAppearanceTemplate::load(const std::vector<uint8_t> &image)
{
    using swg::terrain::ParseReport;
    ParseReport report;
    if (image.size() < 12)
    {
        m_loadError = "ProceduralTerrainAppearanceTemplate::load - the file is too small";
        return;
    }
    // the first block must be FORM MPTA / PTAT, anything else is ignored by the original; there that leaves an empty template
    const uint32_t form = (static_cast<uint32_t>(image[8]) << 24) | (static_cast<uint32_t>(image[9]) << 16) | (static_cast<uint32_t>(image[10]) << 8) | image[11];
    if (form != 0x4d505441u && form != 0x50544154u)
    {
        m_loadError = "ProceduralTerrainAppearanceTemplate::load - not an MPTA / PTAT form";
        return;
    }
    if (!m_terrain->load(image, report))
    {
        m_loadError = report.errors.empty() ? std::string("ProceduralTerrainAppearanceTemplate::load - unsupported file") : report.errors.front();
        return;
    }
    const swg::terrain::TerrainHeader &h = m_terrain->header();
    m_terrainName = h.name;
    m_mapWidthInMeters = h.mapWidth;
    m_chunkWidthInMeters = h.chunkWidth;
    m_numberOfTilesPerChunk = h.tilesPerChunk;
    m_useGlobalWaterTable = h.useGlobalWaterTable;
    m_globalWaterTableHeight = h.globalWaterTableHeight;
    m_globalWaterTableShader = h.globalWaterTableShader;
    m_globalWaterTableShaderSize = h.globalWaterTableShaderSize;
    m_environmentCycleTime = h.environmentCycleTime;
    const swg::terrain::TerrainHeader::FloraTier *tiers[4] = { &h.collidable, &h.nonCollidable, &h.radialNear, &h.radialFar };
    for (int i = 0; i < 4; ++i)
    {
        m_floraTier[i].minimumDistance = tiers[i]->minDist;
        m_floraTier[i].maximumDistance = tiers[i]->maxDist;
        m_floraTier[i].tileSize = tiers[i]->tileSize;
        m_floraTier[i].tileBorder = tiers[i]->tileBorder;
        m_floraTier[i].seed = static_cast<int>(tiers[i]->seed);
    }
    // *(this + 0x94) = mapWidth... *(this + 0x28) / (float)*(this + 0x2c)
    m_tileWidthInMeters = m_chunkWidthInMeters / static_cast<float>(m_numberOfTilesPerChunk);       // a zero tile count gives infinity as the x87 does
    m_bakedMaps = TerrainBakedMaps(m_terrain->baked());
    // the ChunkGenerator takes the x87 precision of the process: the retail client runs with PC 24.  and the file access of its images (the ramp affectors' and
    // the bitmap families' TGA files, read by TerrainGenerator::load in the original)
    m_generator.reset(new swg::terrain::ChunkGenerator(*m_terrain, X87::precision24() ? swg::terrain::FpPrecision::PC24 : swg::terrain::FpPrecision::PC53, s_imageFileReader));
    if (s_imageFileReader)
    {
        // the original stops on a missing image (Image::load fails inside the load); here the terrain goes on without it and says so
        const std::vector<std::string> &missing = m_generator->missingAssets();
        for (size_t i = 0; i < missing.size(); ++i)
            Warning("ProceduralTerrainAppearanceTemplate: %s: the generator image %s could not be read (its ramp affector does nothing, its bitmap filter masks nothing)", m_terrainName.c_str(),
                    missing[i].c_str());
    }
    m_loaded = true;
}

void ProceduralTerrainAppearanceTemplate::setImageFileReader(const swg::terrain::TerrainFileReader &reader) { s_imageFileReader = reader; }
const swg::terrain::TerrainFileReader &ProceduralTerrainAppearanceTemplate::getImageFileReader() { return s_imageFileReader; }
const std::vector<std::string> &ProceduralTerrainAppearanceTemplate::getMissingImages() const { return m_generator ? m_generator->missingAssets() : s_noMissingImages; }

// for one layer, the active rectangle (type 1) and polygon (type 2) boundaries that have a local water table, then the active sub layers
void ProceduralTerrainAppearanceTemplate::collectWaterBoundaries(const Layer &layer)
{
    for (const Boundary &boundary : layer.boundaries)
    {
        if (boundary.hdr.active && boundary.kind == Boundary::Polygon && boundary.localWaterTable)
            m_waterBoundaries.push_back(WaterBoundary(&boundary, boundary.waterHeight));
        if (boundary.hdr.active && boundary.kind == Boundary::Rectangle && boundary.localWaterTable)
            m_waterBoundaries.push_back(WaterBoundary(&boundary, boundary.waterHeight));
    }
    for (const std::unique_ptr<Layer> &child : layer.children)
        if (child->hdr.active)
            collectWaterBoundaries(*child);
}

void ProceduralTerrainAppearanceTemplate::prepareWaterBoundaries()
{
    m_waterBoundaries.clear();
    for (const std::unique_ptr<Layer> &layer : m_terrain->layers())
        if (layer->hdr.active)
            collectWaterBoundaries(*layer);
}

bool ProceduralTerrainAppearanceTemplate::getWaterHeight(const Vector &position, float &height) const
{
    bool found = m_useGlobalWaterTable;
    float best = kLowest;
    if (found)
        best = m_globalWaterTableHeight;
    for (const WaterBoundary &entry : m_waterBoundaries)
    {
        if (entry.first->isWithin(position.x, position.z) != 0.0f)         // fcmp with 0.0 (the virtual at +0x24 returns the fuzzy value)
        {
            if (entry.second > best)                                        // the larger of the two
                best = entry.second;
            found = true;
        }
    }
    if (found)
        height = best;
    return found;
}
