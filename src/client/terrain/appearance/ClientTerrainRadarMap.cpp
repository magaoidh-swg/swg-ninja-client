// the terrain radar map renderer, see ClientTerrainRadarMap.h
#include "ClientTerrainRadarMap.h"

#include "ClientTerrainClientChunk.h"
#include "Fatal.h"
#include "Log.h"
#include "Shader.h"
#include "ShaderTemplateList.h"
#include "StaticShader.h"
#include "Tag.h"
#include "Texture.h"
#include "TextureList.h"
#include "TerrainQuadTree.h"
#include "X87Precision.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cmath>
#include <cstdio>

typedef TerrainQuadTree::Node Node;

namespace
{
    // truncation of the x87 stack top
    int truncate(double v) { return static_cast<int>(v); }

    int s_reportedTextures = 0;
}

// Diagnostic of the reconstruction (not in the original): what the radar texture holds, for the first textures of a run and every 20th after them (every texture while
// SWG_RECON_RADAR_DUMP is set: the replay test judges the textures made after the scene loaded, whenever that was).  The light vector, the pixels the terrain covered, how
// many colours, the brightness range.  It is written as [radardiag] lines of the client log.
void ClientTerrainRadarMap::reportTexture(const unsigned char *pixels, int pitch, int size, unsigned background, bool drawCells)
{
    const int index = s_reportedTextures++;
    char dumpDirectory[512];
    const DWORD dumpLength = GetEnvironmentVariableA("SWG_RECON_RADAR_DUMP", dumpDirectory, sizeof(dumpDirectory));
    const bool dumping = dumpLength > 0 && dumpLength < sizeof(dumpDirectory) - 32;
    if (!dumping && index >= 3 && (index % 20) != 0)
        return;
    int covered = 0;
    unsigned minimum = 255u * 3u, maximum = 0u;
    unsigned long long sum = 0;
    const int kTracked = 256;
    unsigned colours[kTracked] = {};
    int counts[kTracked] = {};
    int colourCount = 0;
    bool moreColours = false;
    for (int row = 0; row < size; ++row)
        for (int column = 0; column < size; ++column)
        {
            const unsigned value = *reinterpret_cast<const unsigned *>(pixels + row * pitch + column * 4);
            if (value == background)
                continue;
            ++covered;
            const unsigned brightness = ((value >> 16) & 0xffu) + ((value >> 8) & 0xffu) + (value & 0xffu);
            minimum = brightness < minimum ? brightness : minimum;
            maximum = brightness > maximum ? brightness : maximum;
            sum += brightness;
            int c = 0;
            while (c < colourCount && colours[c] != value)
                ++c;
            if (c < colourCount)
                ++counts[c];
            else if (colourCount < kTracked)
            {
                colours[colourCount] = value;
                counts[colourCount++] = 1;
            }
            else
                moreColours = true;
        }
    int dominant = -1;
    for (int c = 0; c < colourCount; ++c)
        if (dominant < 0 || counts[c] > counts[dominant])
            dominant = c;
    const Vector &light = ClientProceduralTerrainAppearance::getLastCameraPosition();
    // SWG_RECON_RADAR_DUMP=<directory>: the texture is also written there as radar_<n>.tga (32 bit, top row first as in memory)
    if (dumping)
    {
        char path[600];
        std::snprintf(path, sizeof(path), "%s\\radar_%d.tga", dumpDirectory, index);
        if (FILE *const file = std::fopen(path, "wb"))
        {
            const unsigned char header[18] = { 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, static_cast<unsigned char>(size & 0xff), static_cast<unsigned char>(size >> 8),
                                               static_cast<unsigned char>(size & 0xff), static_cast<unsigned char>(size >> 8), 32, 0x28 };
            std::fwrite(header, 1, sizeof(header), file);
            for (int row = 0; row < size; ++row)
                std::fwrite(pixels + row * pitch, 4, static_cast<size_t>(size), file);
            std::fclose(file);
        }
    }
    Log::write("[radardiag] radar texture %d: drawCells=%d light=(%.3f %.3f %.3f) covered %d of %d pixels, %d%s colours, dominant 0x%08x on %.1f %%, brightness (r+g+b)/3 %u .. %u mean %.1f, "
               "background 0x%08x",
               index, drawCells ? 1 : 0, static_cast<double>(light.x), static_cast<double>(light.y), static_cast<double>(light.z), covered, size * size, colourCount,
               moreColours ? "+" : "", dominant >= 0 ? colours[dominant] : 0u, (dominant >= 0 && covered) ? 100.0 * counts[dominant] / covered : 0.0,
               covered ? minimum / 3u : 0u, covered ? maximum / 3u : 0u, covered ? static_cast<double>(sum) / (3.0 * covered) : 0.0, background);
}

ClientTerrainRadarMap::ClientTerrainRadarMap(ClientProceduralTerrainAppearance &appearance, TerrainQuadTree &tree, int tilesPerChunk, int pad)
    : m_radarTexture(nullptr),
      m_filteredTexture(nullptr),
      m_radarShader(nullptr),
      m_filteredShader(nullptr),
      m_tilesPerChunk(tilesPerChunk),
      m_pad(pad),
      m_tree(tree),
      m_appearance(appearance)
{
}

ClientTerrainRadarMap::~ClientTerrainRadarMap()
{
    if (m_radarTexture)
    {
        m_radarTexture->release();
        m_radarTexture = nullptr;
    }
    if (m_filteredTexture)
    {
        m_filteredTexture->release();
        m_filteredTexture = nullptr;
    }
    if (m_radarShader)
    {
        m_radarShader->release();
        m_radarShader = nullptr;
    }
    if (m_filteredShader)
    {
        m_filteredShader->release();
        m_filteredShader = nullptr;
    }
}

// the compares are jb / ja: unsigned
unsigned ClientTerrainRadarMap::clamp(unsigned low, unsigned value, unsigned high)
{
    if (value < low)
        return low;
    if (value > high)
        return high;
    return value;
}

bool ClientTerrainRadarMap::renderCells(unsigned char *pixels, int pitch, int size, const Vector &minimum, const Vector &maximum) const
{
    const X87::Rounder rd;
    const double extentX = rd(static_cast<double>(maximum.x) - static_cast<double>(minimum.x));
    if (extentX == 0.0)
        return true;
    const float scale = static_cast<float>(rd(static_cast<double>(size) / extentX));
    const int pitchPixels = (pitch + ((pitch >> 31) & 3)) >> 2;
    const int cells = m_tilesPerChunk * 2;
    const Vector &light = ClientProceduralTerrainAppearance::getLastCameraPosition();

    TerrainQuadTree::Iterator it(m_tree.getTopNode());
    for (Node *node = it.getCurNode(); node;)
    {
        // the node must overlap the square: max >= min on x and z, min < max on x and z (the compares are the ordered ones of the original)
        const BoxExtent &extent = node->getBoxExtent();
        if (extent.getMax().x < minimum.x || extent.getMax().z < minimum.z || !(extent.getMin().x < maximum.x) || !(extent.getMin().z < maximum.z))
        {
            node = it.advance();
            continue;
        }
        if (!node->isSelectedForRender())
        {
            node = it.descend();
            continue;
        }
        ClientProceduralTerrainAppearance::ClientChunk *chunk = static_cast<ClientProceduralTerrainAppearance::ClientChunk *>(node->getChunk());
        if (!chunk)
        {
            node = it.advance();
            continue;
        }

        const double cellExtended = rd(static_cast<double>(chunk->getChunkWidthInMeters()) / static_cast<double>(cells));      // fidiv
        const float cellWidth = static_cast<float>(cellExtended);
        const float cellPixels = static_cast<float>(rd(cellExtended * static_cast<double>(scale)));
        const swg::terrain::Array2d<swg::terrain::PackedRgb> *colors = chunk->getData().getColorMap();                     // +0xc4
        const swg::terrain::Array2d<swg::terrain::Vec3f> *normals = chunk->getData().getVertexNormalMap();                // +0xd8

        float z0 = extent.getMin().z;
        for (int row = 0; row <= cells; ++row)
        {
            if (!(z0 < maximum.z))
                break;
            const double z1 = rd(static_cast<double>(z0) + static_cast<double>(cellWidth));
            if (!(z1 < minimum.z))
            {
                const double zPixelsExtended = rd(rd(static_cast<double>(z0) - static_cast<double>(minimum.z)) * static_cast<double>(scale));
                const float zPixels = static_cast<float>(zPixelsExtended);
                const int rowFirstRaw = truncate(zPixelsExtended);
                const int rowFirst = rowFirstRaw > 0 ? rowFirstRaw : 0;
                const int rowLastRaw = truncate(rd(static_cast<double>(zPixels) + static_cast<double>(cellPixels)));
                const int rowLast = rowLastRaw < size - 1 ? rowLastRaw : size - 1;
                if (rowLast < 0 || rowLast < rowFirst)
                {
                    Warning("An error occured in radar shader generation z. next_texture_z=%d, start_texture_z=%d, world_diff_z_times_texelsPerMeter=%f", rowLast, rowFirst, static_cast<double>(zPixels));
                    return false;
                }
                float x0 = extent.getMin().x;
                for (int column = 0; column <= cells; ++column)
                {
                    if (!(x0 < maximum.x))
                        break;
                    const double x1 = rd(static_cast<double>(x0) + static_cast<double>(cellWidth));
                    if (!(x1 < minimum.x))
                    {
                        const double xPixelsExtended = rd(rd(static_cast<double>(x0) - static_cast<double>(minimum.x)) * static_cast<double>(scale));
                        const float xPixels = static_cast<float>(xPixelsExtended);
                        const int columnFirstRaw = truncate(xPixelsExtended);
                        const int columnFirst = columnFirstRaw > 0 ? columnFirstRaw : 0;
                        const int columnLastRaw = truncate(rd(static_cast<double>(xPixels) + static_cast<double>(cellPixels)));
                        const int columnLast = columnLastRaw < size - 1 ? columnLastRaw : size - 1;
                        if (columnLast < 0 || columnLast < columnFirst)
                        {
                            Warning("An error occured in radar shader generation x. next_texture_x=%d, start_texture_x=%d, world_diff_x_times_texelsPerMeter=%f", columnLast, columnFirst, static_cast<double>(xPixels));
                            return false;
                        }
                        // the lit colour of the cell: the vertex normal against the light vector, scaled to 0 .. 1
                        const swg::terrain::Vec3f &n = normals->data[normals->width * row + column];
                        const double dot = rd(rd(rd(static_cast<double>(n.z) * static_cast<double>(light.z)) + rd(static_cast<double>(n.y) * static_cast<double>(light.y))) +
                                              rd(static_cast<double>(light.x) * static_cast<double>(n.x)));
                        const double lit = rd(rd(dot * 0.5) + 0.5);
                        const swg::terrain::PackedRgb &rgb = colors->data[colors->width * (m_pad + row) + m_pad + column];
                        const unsigned char r = static_cast<unsigned char>(truncate(rd(static_cast<double>(rgb.r) * lit)));
                        const unsigned char g = static_cast<unsigned char>(truncate(rd(static_cast<double>(rgb.g) * lit)));
                        const unsigned char b = static_cast<unsigned char>(truncate(rd(static_cast<double>(rgb.b) * lit)));
                        const unsigned color = ((((0xffffff00u | r) << 8) | g) << 8) | b;
                        // the first pixel is rowFirst * pitch + columnFirst * 4; the rows below it are one `pitch / 4` dwords apart (the original steps by pitchPixels * 4 bytes)
                        for (int c = columnFirst; c <= columnLast; ++c)
                        {
                            unsigned char *at = pixels + rowFirst * pitch + c * 4;
                            for (int rr = rowFirst; rr <= rowLast; ++rr, at += pitchPixels * 4)
                                *reinterpret_cast<unsigned *>(at) = color;
                        }
                    }
                    x0 = static_cast<float>(x1);
                }
            }
            z0 = static_cast<float>(z1);
        }
        node = it.advance();
    }
    return true;
}

Shader *ClientTerrainRadarMap::getShaderAndTexture(int size, bool radar, Texture *&texture)
{
    Shader *&shader = radar ? m_radarShader : m_filteredShader;
    Texture *&slot = radar ? m_radarTexture : m_filteredTexture;
    if (!shader)
        shader = ShaderTemplateList::fetchModifiableShader(radar ? "shader/uicanvas_radar.sht" : "shader/uicanvas_filtered.sht");
    if (slot)
    {
        if (slot->getWidth() == size)
        {
            texture = slot;
            return shader;
        }
        slot->release();
    }
    TextureFormat formats[1] = { TF_ARGB_8888 };
    slot = TextureList::fetch(false, false, size, size, 1, formats, 1);
    shader->getStaticShader()->setTexture(TAG_STR("MAIN"), *slot);
    texture = slot;
    return shader;
}

void ClientTerrainRadarMap::generate(const Vector &position, float radius, int size, Result &result, bool radar, const float color[4], bool drawCells)
{
    const X87::Rounder rd;
    Texture *texture = nullptr;
    Shader *shader = getShaderAndTexture(size, radar, texture);
    Texture::LockData lockData(TF_ARGB_8888, CF_none, 0, 0, 0, size, size, true);
    texture->lock(lockData);
    unsigned char *pixels = static_cast<unsigned char *>(lockData.getPixelData());
    const int pitch = lockData.getPitch();

    // the background: alpha, red, green, blue = ftol(channel * 255), the unsigned clamp to 0 .. 255 (the first channel is only limited at the top)
    const double scale255 = 255.0;
    unsigned alpha = static_cast<unsigned>(truncate(rd(static_cast<double>(color[0]) * scale255)));
    if (alpha > 0xffu)
        alpha = 0xffu;
    const unsigned red = clamp(0u, static_cast<unsigned>(truncate(rd(static_cast<double>(color[1]) * scale255))), 0xffu);
    const unsigned green = clamp(0u, static_cast<unsigned>(truncate(rd(static_cast<double>(color[2]) * scale255))), 0xffu);
    const unsigned blue = clamp(0u, static_cast<unsigned>(truncate(rd(static_cast<double>(color[3]) * scale255))), 0xffu);
    const unsigned background = (((((alpha << 8) | red) << 8) | green) << 8) | blue;
    for (int row = 0; row < size; ++row)
        for (int column = 0; column < size; ++column)
            *reinterpret_cast<unsigned *>(pixels + row * pitch + column * 4) = background;

    const float minimumX = static_cast<float>(rd(static_cast<double>(position.x) - static_cast<double>(radius)));
    const float minimumZ = static_cast<float>(rd(static_cast<double>(position.z) - static_cast<double>(radius)));
    if (drawCells)
    {
        const Vector minimum(minimumX, 0.0f, minimumZ);
        const Vector maximum(static_cast<float>(rd(static_cast<double>(radius) + static_cast<double>(position.x))), 0.0f, static_cast<float>(rd(static_cast<double>(radius) + static_cast<double>(position.z))));
        renderCells(pixels, pitch, size, minimum, maximum);
    }
    reportTexture(pixels, pitch, size, background, drawCells);                               // diagnostic, not in the original
    texture->unlock(lockData);
    shader->fetch();                                                                         // ++users
    result.shader = shader;
    result.x = minimumX;
    result.y = 0.0f;
    result.z = minimumZ;
}
