// ClientProceduralTerrainAppearance::ClientChunk::createBlend
// ClientTerrainBlend.h
//
//
// What the function calls and the reconstruction takes as an interface (Resolver; the TerrainShaderManager is in src/client/terrain/wiring):
//   getTextures(info, &texture0, &texture1)  one quarter / one half / three quarter blend shader
//   getMainTexture(shader, 'MAIN', &texture) getShader(result)  (cached StaticShader for the texture / orientation list)
// and the two config switches (disableTerrainBlending) and the flag the caller computes from shaderGroupUseFirstChildOnly
// and ClientCreateChunkData +0x14 (chunk distance threshold, 64.0f).
//
// Result layout (0x40 bytes, 16 dwords):
//   +0x00 texture0  +0x04 texture1 (the centre tile's own textures)   +0x08 number of blend layers (0..3)
//   +0x0c layerTexture[3]   +0x18 layerTexture1[3]   +0x24 layerMask[3] (the 'MAIN' texture of the blend shader)   +0x30 orientation[3]
//   0x3c shader
#ifndef SWG_CLIENT_TERRAIN_CLIENTTERRAINBLEND_H
#define SWG_CLIENT_TERRAIN_CLIENTTERRAINBLEND_H

#include "ChunkData.h"

#include <cstddef>
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class ClientTerrainBlend
{
public:
    struct Result
    {
        const void *texture0;               // +0x00
        const void *texture1;               // +0x04
        int         layerCount;             // +0x08
        const void *layerTexture0[3];       // +0x0c
        const void *layerTexture1[3];       // +0x18
        const void *layerMask[3];           // +0x24
        int         orientation[3];         // +0x30
        const void *shader;                 // +0x3c
    };
    SWG_ORIGINAL_LAYOUT(sizeof(Result) == 0x40, "ClientChunk blend record is 16 dwords");
    SWG_ORIGINAL_LAYOUT(offsetof(Result, layerTexture0) == 0x0c && offsetof(Result, layerMask) == 0x24 && offsetof(Result, orientation) == 0x30 && offsetof(Result, shader) == 0x3c, "layout");

    // the services of the TerrainShaderManager that the blend selection uses
    class Resolver
    {
    public:
        virtual ~Resolver() {}
        virtual void getTextures(const swg::terrain::ShaderInfo &info, const void *&texture0, const void *&texture1) = 0;
        virtual const void *getOneQuarterShader() = 0;
        virtual const void *getOneHalfShader() = 0;
        virtual const void *getThreeQuarterShader() = 0;
        virtual bool getMainTexture(const void *shader, const void *&texture) = 0;
        virtual const void *getShader(const Result &result) = 0;
        // a user of a shader handed out by getShader lets go of it (the use count of its cache entry goes down; the retail exe has no caller)
        virtual void releaseShader(const void *shader) { (void)shader; }
        // the cached blend shaders that nothing uses for five seconds are released and dropped (ClientProceduralTerrainAppearance::alter)
        virtual void alter(float elapsedTime) { (void)elapsedTime; }
    };

    // `x`, `z`: pole of the tile inside the shader map (the caller passes padding + 2 * tile).  `useFirstChildOnly`: the flag that the
    // caller computes (ConfigClientTerrain::shaderGroupUseFirstChildOnly || createData +0x14 >= 64.0f): every ShaderInfo then has its child choice
    // forced to 0 (a blend layer's last entry keeps its own choice when the flag is off).  `disableBlending`: ConfigClientTerrain::disableTerrainBlending.
    static void select(const swg::terrain::Array2d<swg::terrain::ShaderInfo> &shaderMap, int x, int z, bool useFirstChildOnly, bool disableBlending,
                       Resolver &resolver, Result &result);
};

#endif
