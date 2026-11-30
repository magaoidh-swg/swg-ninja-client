// ClientChunk::create, getHeightAt, see ClientTerrainChunk.h
#include "ClientTerrainChunk.h"

#include "ClientTerrainArrayPools.h"
#include "ClientTerrainTables.h"
#include "Colors.h"
#include "X87Precision.h"

#include <atomic>
#include <cmath>
#include <cstring>

using swg::terrain::Array2d;
using swg::terrain::CreateChunkBuffer;
using swg::terrain::EnvironmentInfo;
using swg::terrain::FloraInfo;
using swg::terrain::ShaderInfo;
using swg::terrain::Vec3f;

namespace
{
    // BoxExtent::calculateCenterAndRadius with the x87 precision control modelled (the shared BoxExtent version is exact only at 53 bits)
    // centre = (min + max) * 0.5 (the z sum goes through a float), half extent = (max - min) rounded to float, times 0.5, radius = sqrt(z*z + y*y + x*x)
    Sphere calculateSphere(const Vector &mn, const Vector &mx)
    {
        const X87::Rounder r;
        auto f = [](double v) { return static_cast<float>(v); };
        auto d = [](float v) { return static_cast<double>(v); };
        const double sumX = r(d(mn.x) + mx.x);
        const double sumY = r(d(mx.y) + mn.y);
        const float sumZ = f(r(d(mx.z) + mn.z));
        const float cx = f(r(sumX * 0.5)), cy = f(r(sumY * 0.5)), cz = f(r(d(sumZ) * 0.5));
        const float dx = f(r(d(mx.x) - mn.x)), dy = f(r(d(mx.y) - mn.y)), dz = f(r(d(mx.z) - mn.z));
        const float inverse = f(r(1.0 / 2.0));
        const float hx = f(r(d(dx) * inverse)), hy = f(r(d(dy) * inverse)), hz = f(r(d(dz) * inverse));
        const float radius = f(r(std::sqrt(r(r(r(d(hz) * hz) + r(d(hy) * hy)) + r(d(hx) * hx)))));
        return Sphere(Vector(cx, cy, cz), radius);
    }

    // copies `count` elements from the generator's map into a chunk array (the copy length is that of the chunk array: a pooled array keeps the
    // dimensions of its first use, the original does not look at the source dimensions)
    template <class T> void copyMap(Array2d<T> *destination, const Array2d<T> &source)
    {
        const size_t count = static_cast<size_t>(destination->width) * static_cast<size_t>(destination->height);
        std::memcpy(destination->data, source.data, count * sizeof(T));
    }
}

ClientTerrainChunk::ClientTerrainChunk()
:   m_chunkX(0),
    m_chunkZ(0),
    m_chunkWidth(0.0f),
    m_neighbourMask(0),
    m_pad(0),
    m_extent(),
    m_shaderSets(),
    m_shaderManager(nullptr),
    m_shaderMap(nullptr),
    m_floraStaticCollidable(nullptr),
    m_floraStaticNonCollidable(nullptr),
    m_floraDynamicNear(nullptr),
    m_floraDynamicFar(nullptr),
    m_environmentMap(nullptr),
    m_colorMap(nullptr),
    m_vertexNormalMap(nullptr),
    m_passableMap(nullptr),
    m_hasOccluder(false),
    m_occluderVertices(),
    m_occluderIndices(),
    m_geometryStamp(0)
{
}

// improvement (new code, no counterpart in the original): chunks are built on the terrain worker too, so the counter is atomic; 0 is never drawn
uint64_t ClientTerrainChunk::newGeometryStamp()
{
    static std::atomic<uint64_t> s_next(0);
    return ++s_next;
}

ClientTerrainChunk::~ClientTerrainChunk()
{
    // every shader set is destroyed; the arrays go back to the free lists under the lock
    for (size_t i = 0; i < m_shaderSets.size(); ++i)
        delete m_shaderSets[i];
    m_shaderSets.clear();
    releaseArrays();
}

void ClientTerrainChunk::releaseArrays()
{
    ClientTerrainArrayPools::lock();
    ClientTerrainArrayPools::release(ClientTerrainArrayPools::PK_color, m_colorMap);
    m_colorMap = nullptr;
    ClientTerrainArrayPools::release(ClientTerrainArrayPools::PK_shader, m_shaderMap);
    m_shaderMap = nullptr;
    ClientTerrainArrayPools::release(ClientTerrainArrayPools::PK_floraStatic, m_floraStaticCollidable);
    m_floraStaticCollidable = nullptr;
    ClientTerrainArrayPools::release(ClientTerrainArrayPools::PK_floraStatic, m_floraStaticNonCollidable);
    m_floraStaticNonCollidable = nullptr;
    ClientTerrainArrayPools::release(ClientTerrainArrayPools::PK_floraDynamic, m_floraDynamicNear);
    m_floraDynamicNear = nullptr;
    ClientTerrainArrayPools::release(ClientTerrainArrayPools::PK_floraDynamic, m_floraDynamicFar);
    m_floraDynamicFar = nullptr;
    ClientTerrainArrayPools::release(ClientTerrainArrayPools::PK_environment, m_environmentMap);
    m_environmentMap = nullptr;
    ClientTerrainArrayPools::release(ClientTerrainArrayPools::PK_vector, m_vertexNormalMap);
    m_vertexNormalMap = nullptr;
    ClientTerrainArrayPools::release(ClientTerrainArrayPools::PK_byte, m_passableMap);
    m_passableMap = nullptr;
    ClientTerrainArrayPools::unlock();
}

void ClientTerrainChunk::create(const CreateParameters &parameters, const Options &options, ClientTerrainBlend::Resolver &resolver)
{
    const CreateChunkBuffer &maps = *parameters.maps;
    const int tiles = parameters.tilesPerChunk;

    m_chunkX = parameters.chunkX;
    m_chunkZ = parameters.chunkZ;
    m_chunkWidth = parameters.chunkWidth;
    m_pad = parameters.pad;
    m_neighbourMask = parameters.neighbourMask;
    m_shaderManager = parameters.shaderManager;

    // 1. the pooled copies of the generator's maps
    ClientTerrainArrayPools::lock();
    m_vertexNormalMap = ClientTerrainArrayPools::acquire<Vec3f>(ClientTerrainArrayPools::PK_vector, maps.vertexNormalMap.width, maps.vertexNormalMap.height);
    m_shaderMap = ClientTerrainArrayPools::acquire<ShaderInfo>(ClientTerrainArrayPools::PK_shader, maps.shaderMap.width, maps.shaderMap.height);
    m_floraStaticCollidable = ClientTerrainArrayPools::acquire<FloraInfo>(ClientTerrainArrayPools::PK_floraStatic, maps.floraStaticCollidableMap.width, maps.floraStaticCollidableMap.height);
    m_floraStaticNonCollidable = ClientTerrainArrayPools::acquire<FloraInfo>(ClientTerrainArrayPools::PK_floraStatic, maps.floraStaticNonCollidableMap.width, maps.floraStaticNonCollidableMap.height);
    m_floraDynamicNear = ClientTerrainArrayPools::acquire<FloraInfo>(ClientTerrainArrayPools::PK_floraDynamic, maps.floraDynamicNearMap.width, maps.floraDynamicNearMap.height);
    m_floraDynamicFar = ClientTerrainArrayPools::acquire<FloraInfo>(ClientTerrainArrayPools::PK_floraDynamic, maps.floraDynamicFarMap.width, maps.floraDynamicFarMap.height);
    m_environmentMap = ClientTerrainArrayPools::acquire<EnvironmentInfo>(ClientTerrainArrayPools::PK_environment, maps.environmentMap.width, maps.environmentMap.height);
    m_colorMap = ClientTerrainArrayPools::acquire<swg::terrain::PackedRgb>(ClientTerrainArrayPools::PK_color, maps.colorMap.width, maps.colorMap.height);
    m_passableMap = ClientTerrainArrayPools::acquire<uint8_t>(ClientTerrainArrayPools::PK_byte, maps.passableMap.width, maps.passableMap.height);
    ClientTerrainArrayPools::unlock();

    copyMap(m_shaderMap, maps.shaderMap);
    copyMap(m_vertexNormalMap, maps.vertexNormalMap);
    copyMap(m_floraStaticCollidable, maps.floraStaticCollidableMap);
    copyMap(m_floraStaticNonCollidable, maps.floraStaticNonCollidableMap);
    copyMap(m_floraDynamicNear, maps.floraDynamicNearMap);
    copyMap(m_floraDynamicFar, maps.floraDynamicFarMap);
    copyMap(m_environmentMap, maps.environmentMap);
    copyMap(m_colorMap, maps.colorMap);
    copyMap(m_passableMap, maps.passableMap);

    // 2. the tiles
    m_extent.setNegative();                      // min = Vector::maxXYZ, max = Vector::negativeMaxXYZ (the sphere is rewritten below)
    BoxExtent tileExtent;

    const X87::Rounder r;
    // fld chunkWidth ; fmul 0.25 ; fidiv tiles ; fstp float
    const float textureScale = static_cast<float>(r(r(static_cast<double>(m_chunkWidth) * 0.25) / tiles));
    const bool firstChildOnly = options.shaderGroupUseFirstChildOnly || parameters.chunkWidth >= 64.0f;

    Vector vertex[9], normal[9];
    PackedArgb colour[9];
    for (int tileZ = 0; tileZ < tiles; ++tileZ)
    {
        for (int tileX = 0; tileX < tiles; ++tileX)
        {
            const int poleX = m_pad + tileX * 2;
            const int poleZ = m_pad + tileZ * 2;

            ClientTerrainBlend::Result blend;
            ClientTerrainBlend::select(*m_shaderMap, poleX, poleZ, firstChildOnly, options.disableTerrainBlending, resolver, blend);

            ShaderSet *set = nullptr;
            for (size_t i = 0; i < m_shaderSets.size(); ++i)
            {
                if (reinterpret_cast<const void *>(m_shaderSets[i]->getShader()) == blend.shader)
                {
                    set = m_shaderSets[i];
                    break;
                }
            }
            if (!set)
            {
                set = new ShaderSet(reinterpret_cast<const Shader *>(blend.shader));
                m_shaderSets.push_back(set);
            }
            const int passes = blend.layerCount + 1;

            tileExtent.setNegative();            // local box = maxXYZ / negativeMaxXYZ (the sphere is rewritten by calculateCenterAndRadius below)
            for (int k = 0; k < 9; ++k)
            {
                const ClientTerrainTables::TileVertex &tv = ClientTerrainTables::kTileVertexTable[k];
                const int x = tv.dx + poleX;
                const int z = tv.dz + poleZ;

                const Vec3f &position = maps.vertexPositionMap.data[maps.vertexPositionMap.width * z + x];
                vertex[k] = Vector(position.x, position.y, position.z);
                const Vec3f &n = maps.vertexNormalMap.data[maps.vertexNormalMap.width * z + x];
                normal[k] = Vector(n.x, n.y, n.z);

                const swg::terrain::PackedRgb *source = reinterpret_cast<const swg::terrain::PackedRgb *>(maps.colorMap.data) + (maps.colorMap.width * z + x);
                PackedRgb rgb(source->r, source->g, source->b);
                colour[k] = PackedArgb(rgb.convert(1.0f));
                if (options.showShaderPassability)
                {
                    const bool passable = maps.passableMap.data[maps.passableMap.width * z + x] != 0;
                    rgb = PackedRgb::linearInterpolate(rgb, passable ? PackedRgb::solidWhite : PackedRgb::solidBlack, 0.6f);
                    colour[k] = PackedArgb(rgb.convert(1.0f));
                }

                m_extent.updateMinAndMax(vertex[k]);
                tileExtent.updateMinAndMax(vertex[k]);
            }
            tileExtent.setSphere(calculateSphere(tileExtent.getMin(), tileExtent.getMax()));

            const Vector &mn = tileExtent.getMin();
            const Vector &mx = tileExtent.getMax();
            const float rect[4] = { mn.x, mn.z, mx.x, mx.z };
            const bool excluded = maps.excludeMap.data[maps.excludeMap.width * poleZ + poleX] != 0 && parameters.excludeEnabled;

            ShaderSet::BlendRecord record;
            record.orientation[0] = blend.orientation[0];
            record.orientation[1] = blend.orientation[1];
            record.orientation[2] = blend.orientation[2];
            record.shader = reinterpret_cast<const Shader *>(blend.shader);
            set->addPrimitive(tileX, tileZ, vertex, normal, colour, passes, textureScale, record, tileExtent.getSphere(), rect, excluded);
            set->setNeighbourDetail(m_neighbourMask, tiles);
        }
    }

    // improvement: this build's geometry stamp (no effect on behaviour: getHeightAt never reads it)
    m_geometryStamp = newGeometryStamp();

    // 3. the chunk extent
    m_extent.setSphere(calculateSphere(m_extent.getMin(), m_extent.getMax()));
    {
        Sphere sphere = m_extent.getSphere();
        sphere.setRadius(static_cast<float>(r(static_cast<double>(sphere.getRadius()) + 0.001f)));     // fadd (0.001f)
        m_extent.setSphere(sphere);
    }

    // 4. the occluder geometry
    m_hasOccluder = false;
    m_occluderVertices.clear();
    m_occluderIndices.clear();
    if (options.useOcclusion)
    {
        m_hasOccluder = true;
        if (!options.useRealGeometryForOcclusion)
        {
            // a box under the chunk (the lower four corners are at -1000)
            const Vector mn = m_extent.getMin();
            const Vector mx = m_extent.getMax();
            const float bottom = -1000.0f;
            m_occluderVertices.push_back(Vector(mn.x, bottom, mn.z));
            m_occluderVertices.push_back(Vector(mx.x, bottom, mn.z));
            m_occluderVertices.push_back(Vector(mn.x, mn.y, mn.z));
            m_occluderVertices.push_back(Vector(mx.x, mn.y, mn.z));
            m_occluderVertices.push_back(Vector(mn.x, bottom, mx.z));
            m_occluderVertices.push_back(Vector(mx.x, bottom, mx.z));
            m_occluderVertices.push_back(Vector(mn.x, mn.y, mx.z));
            m_occluderVertices.push_back(Vector(mx.x, mn.y, mx.z));
            static const int boxIndices[36] =
            {
                0, 2, 3,  0, 1, 3,  1, 3, 7,  1, 7, 5,  2, 6, 3,  6, 7, 3,
                0, 6, 2,  0, 4, 6,  0, 5, 4,  0, 1, 5,  6, 5, 7,  6, 4, 5
            };
            m_occluderIndices.assign(boxIndices, boxIndices + 36);
        }
        else
        {
            const int poles = tiles * 2 + 1;
            for (int z = m_pad; z < m_pad + poles; ++z)
                for (int x = m_pad; x < m_pad + poles; ++x)
                {
                    const Vec3f &p = maps.vertexPositionMap.data[maps.vertexPositionMap.width * z + x];
                    m_occluderVertices.push_back(Vector(p.x, p.y, p.z));
                }
            for (int tileZ = 0; tileZ < tiles; ++tileZ)
                for (int tileX = 0; tileX < tiles; ++tileX)
                {
                    if (maps.excludeMap.data[maps.excludeMap.width * (m_pad + tileZ * 2) + m_pad + tileX * 2] != 0)
                        continue;
                    for (int t = 0; t < 8; ++t)
                    {
                        const int *e = ClientTerrainTables::kOccluderTriangleTable[t];
                        for (int c = 0; c < 3; ++c)
                            m_occluderIndices.push_back((e[c * 2 + 1] + tileZ * 2) * poles + e[c * 2] + tileX * 2);
                    }
                }
        }
    }
}

bool ClientTerrainChunk::getHeightAt(const Vector &position, float *height, Vector *normal) const
{
    // with or without the normal: a vertical segment from 0.1 above to 0.1 below the chunk's box
    const Vector &mn = m_extent.getMin();
    const Vector &mx = m_extent.getMax();
    const Vector top(position.x, mx.y + 0.1f, position.z);
    const Vector bottom(position.x, mn.y - 0.1f, position.z);
    float time = 0.0f;
    if (!m_extent.testSphereOnly(top, bottom, nullptr, &time))
        return false;
    TerrainCollisionInfo info;
    std::memset(&info, 0, sizeof(info));
    info.point = Vector(position.x, bottom.y, position.z);
    for (size_t i = 0; i < m_shaderSets.size(); ++i)
    {
        if (m_shaderSets[i]->findTriangle(top, bottom, info))
        {
            if (height)
                *height = info.point.y;
            if (normal)
                *normal = info.normal;
            return true;
        }
    }
    return false;
}

bool ClientTerrainChunk::getHeightAt(const Vector &position, float *height) const
{
    return getHeightAt(position, height, nullptr);
}
