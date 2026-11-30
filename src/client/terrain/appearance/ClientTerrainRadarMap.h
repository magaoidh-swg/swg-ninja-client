// the terrain radar / map renderer of ClientProceduralTerrainAppearance (unnamed class, 0x20 bytes, two instances at appearance +0x244 / +0x248)
// The name TerrainRadarMap is inferred from what it does.
// ClientTerrainRadarMap.h -- renders the selected terrain chunks as a top-down colour map into a texture (the radar / planet map of the UI): every cell of every selected chunk that touches
// the requested square is filled with its vertex colour lit by the vertex normal against a light vector, the rest of the texture is a background colour.
//
#ifndef SWG_CLIENT_TERRAIN_APPEARANCE_CLIENTTERRAINRADARMAP_H
#define SWG_CLIENT_TERRAIN_APPEARANCE_CLIENTTERRAINRADARMAP_H

#include "ClientProceduralTerrainAppearance.h"
#include "Vector.h"

class Shader;
class StaticShader;
class Texture;
class TerrainQuadTree;

class ClientTerrainRadarMap
{
public:
    // the result of generate(): the shader (one more user), the lower left corner of the square in world x / y(0) / z
    typedef ClientProceduralTerrainAppearance::RadarMapResult Result;

    ClientTerrainRadarMap(ClientProceduralTerrainAppearance &appearance, TerrainQuadTree &tree, int tilesPerChunk, int pad);
    ~ClientTerrainRadarMap();

    // fills the pixels (ARGB 0xffRRGGBB, `pitch` bytes per row, a `size` x `size` square that covers minimum .. maximum in x / z) for every selected chunk of the tree that
    // overlaps the square.  Returns false when a cell maps to an empty pixel range (the original reports it with Warning and stops).
    bool renderCells(unsigned char *pixels, int pitch, int size, const Vector &minimum, const Vector &maximum) const;

    // the shader and the `size` x `size` texture of the radar (radar = true: uicanvas_radar.sht, texture slot 0) or the filtered map (slot 1); the texture is created on
    // the first use and again when the size changes
    Shader *getShaderAndTexture(int size, bool radar, Texture *&texture);

    // a square of `radius` around `position`, `size` pixels wide, in `color` (alpha, red, green, blue in 0 .. 1) and, with `drawCells`, with the terrain on it
    void generate(const Vector &position, float radius, int size, Result &result, bool radar, const float color[4], bool drawCells);

    // the unsigned clamp of the colour channels (a negative value is a huge unsigned one and becomes the maximum)
    static unsigned clamp(unsigned low, unsigned value, unsigned high);

private:
    // diagnostic of the reconstruction (not in the original): a [radardiag] log line with what the texture holds
    static void reportTexture(const unsigned char *pixels, int pitch, int size, unsigned background, bool drawCells);

    ClientTerrainRadarMap(const ClientTerrainRadarMap &);
    ClientTerrainRadarMap &operator=(const ClientTerrainRadarMap &);

    Texture *m_radarTexture;            // +0x00
    Texture *m_filteredTexture;         // +0x04
    Shader *m_radarShader;              // +0x08
    Shader *m_filteredShader;           // +0x0c
    int m_tilesPerChunk;                // +0x10
    int m_pad;                          // +0x14
    TerrainQuadTree &m_tree;            // +0x18 (a pointer to the tree in the original)
    ClientProceduralTerrainAppearance &m_appearance;   // +0x1c
};

#endif
