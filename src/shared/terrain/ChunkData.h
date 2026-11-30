// ChunkData.h -- binary-exact data layout of the terrain generator's chunk request (TerrainGenerator::GeneratorChunkData) and the
// scratch buffer (TerrainGenerator::CreateChunkBuffer).
#ifndef SWG_SHARED_TERRAIN_CHUNKDATA_H
#define SWG_SHARED_TERRAIN_CHUNKDATA_H

#include "RandomGenerator.h"
#include <cstddef>
#include <cstdint>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

namespace swg { namespace terrain {

template <class T> struct Array2d
{
    int width;
    int height;
    T *data;
    T &at(int x, int z) { return data[z * width + x]; }
    const T &at(int x, int z) const { return data[z * width + x]; }
};

// PackedRgb: 3 bytes (r, g, b).
struct PackedRgb { uint8_t r, g, b; };
// ShaderGroup::Info (3 bytes): priority@+0, familyId@+1, childChoice@+2 (getter = byte / 255.0f,
// setter = (uint8)(int)value); the default constructor zeroes all three.
struct ShaderInfo { uint8_t priority, familyId, childChoice; };
struct FloraInfo { uint8_t a, b; };           // FloraGroup::Info / RadialGroup::Info: 2 bytes per tile (writes a 16 bit default)
struct EnvironmentInfo { uint8_t a; };         // 1 byte per tile
struct Vec3f { float x, y, z; };

#pragma pack(push, 1)
// TerrainGenerator::GeneratorChunkData (size 0x584). All map pointers refer to Array2d objects owned by a CreateChunkBuffer.
struct GeneratorChunkData
{
    int numberOfPoles;                          // +0x000
    float distanceBetweenPoles;                 // +0x004
    int upperPad;                               // +0x008
    float startX, startY, startZ;               // +0x00c start (world position of pole (0,0), y = 0)
    Array2d<float> *heightMap;                  // +0x018
    Array2d<PackedRgb> *colorMap;               // +0x01c
    Array2d<ShaderInfo> *shaderMap;             // +0x020
    Array2d<FloraInfo> *floraStaticCollidableMap;      // +0x024
    Array2d<FloraInfo> *floraStaticNonCollidableMap;   // +0x028
    Array2d<FloraInfo> *floraDynamicNearMap;           // +0x02c
    Array2d<FloraInfo> *floraDynamicFarMap;            // +0x030
    Array2d<EnvironmentInfo> *environmentMap;          // +0x034
    Array2d<Vec3f> *vertexPositionMap;          // +0x038
    Array2d<Vec3f> *vertexNormalMap;            // +0x03c
    Array2d<uint8_t> *excludeMap;               // +0x040
    Array2d<uint8_t> *passableMap;              // +0x044
    const void *shaderGroup;                    // +0x048 (TerrainGenerator + 0x00)
    const void *floraGroup;                     // +0x04c (TerrainGenerator + 0x10)
    const void *radialGroup;                    // +0x050 (TerrainGenerator + 0x20)
    const void *environmentGroup;               // +0x054 (TerrainGenerator + 0x30)
    const void *fractalGroup;                   // +0x058 (TerrainGenerator + 0x40)
    const void *bitmapGroup;                    // +0x05c (TerrainGenerator + 0x44)
    RandomGenerator legacyRandomGenerator;      // +0x060 (embedded, 0x510 bytes: idnum@+0x60, iy@+0x64)
    uint8_t normalsDirty;                       // +0x570
    uint8_t shadersDirty;                       // +0x571
    uint8_t pad572[2];
    float extentMinX, extentMinZ, extentMaxX, extentMaxZ;   // +0x574 chunkExtent (start .. start + (n-1) * distance)
};
#pragma pack(pop)

SWG_ORIGINAL_LAYOUT(sizeof(Array2d<float>) == 12, "Array2d is {width, height, data}");
SWG_PORTABLE_LAYOUT(sizeof(PackedRgb) == 3 && sizeof(ShaderInfo) == 3, "3 byte color / shader entries");
SWG_ORIGINAL_LAYOUT(offsetof(GeneratorChunkData, heightMap) == 0x18, "reads param_1[6]");
SWG_ORIGINAL_LAYOUT(offsetof(GeneratorChunkData, colorMap) == 0x1c, "reads +0x1c");
SWG_ORIGINAL_LAYOUT(offsetof(GeneratorChunkData, shaderMap) == 0x20, "reads +0x20");
SWG_ORIGINAL_LAYOUT(offsetof(GeneratorChunkData, vertexNormalMap) == 0x3c, "reads +0x3c");
SWG_ORIGINAL_LAYOUT(offsetof(GeneratorChunkData, excludeMap) == 0x40, "writes +0x40");
SWG_ORIGINAL_LAYOUT(offsetof(GeneratorChunkData, passableMap) == 0x44, "writes +0x44");
SWG_ORIGINAL_LAYOUT(offsetof(GeneratorChunkData, shaderGroup) == 0x48, "reads +0x48");
SWG_ORIGINAL_LAYOUT(offsetof(GeneratorChunkData, fractalGroup) == 0x58, "reads +0x58");
SWG_ORIGINAL_LAYOUT(offsetof(GeneratorChunkData, legacyRandomGenerator) == 0x60, "stores the seed at +0x60/+0x64");
SWG_ORIGINAL_LAYOUT(offsetof(GeneratorChunkData, normalsDirty) == 0x570, "reads param_2[0x15c]");
SWG_ORIGINAL_LAYOUT(offsetof(GeneratorChunkData, shadersDirty) == 0x571, "reads +0x571");
SWG_ORIGINAL_LAYOUT(offsetof(GeneratorChunkData, extentMinX) == 0x574, "writes param_1[0x15d..0x160]");
SWG_ORIGINAL_LAYOUT(sizeof(GeneratorChunkData) == 0x584, "GeneratorChunkData size");

// CreateChunkBuffer: the 12 maps in member order (ProceduralTerrainAppearance + 0x100 .. 0x190).
struct CreateChunkBuffer
{
    Array2d<float> heightMap;
    Array2d<PackedRgb> colorMap;
    Array2d<ShaderInfo> shaderMap;
    Array2d<FloraInfo> floraStaticCollidableMap, floraStaticNonCollidableMap, floraDynamicNearMap, floraDynamicFarMap;
    Array2d<EnvironmentInfo> environmentMap;
    Array2d<Vec3f> vertexPositionMap, vertexNormalMap;
    Array2d<uint8_t> excludeMap, passableMap;
};
SWG_ORIGINAL_LAYOUT(sizeof(CreateChunkBuffer) == 12 * 12, "CreateChunkBuffer is 12 Array2d (appearance +0x100 .. +0x190)");

}} // namespace swg::terrain

#endif
