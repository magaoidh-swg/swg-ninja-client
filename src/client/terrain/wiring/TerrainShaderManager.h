// TerrainShaderManager
// TerrainShaderManager.h
//
//
// ClientProceduralTerrainAppearance::ShaderManager (RTTI name "TerrainShaderManager") turns the shader families of the terrain file into textures and into the
// blend shaders that the terrain tiles are drawn with:
//   * ctor: one (texture, normal map) pair per family child (filled lazily), the default texture / default normal texture
//     (TextureList), the three blend mask shaders shader/blnd_onequarter.sht, blnd_onehalf.sht, blnd_threequarter.sht
//     (ShaderTemplateList::fetchShader), and the four modifiable terrain blend shaders shader/terrain_%sblend%i.sht (i = 0 .. 3 blend layers, %s is
//     "dot3_" when the DOT3 terrain is enabled: ClientProceduralTerrainAppearance::isDot3Enabled).  the DOT3 path -- the effect effect/dot3_terrain.eft is
//     fetched (+0x34), the blend shaders are shader/terrain_dot3_blend%i.sht, every family child also loads its 'NRML' normal map (the default normal map when the family shader has
//     none) and getShader assigns NRM0 and NRM{n} next to LVL0 / LVL{n}.
//   * getTextures: a shader info without a family (ShaderInfo::familyId == 0 in this build means "no shader": byte +1 of the info) gets the default
//     texture; otherwise the (texture, normal) of the family child the info selects (child 0 when ConfigClientTerrain::shaderGroupUseFirstChildOnly).
//   * getShader: the cache of blend shaders keyed by (layer count, textures of the tile and of every layer, the layer masks): a miss clones the
//     blend shader of that layer count (StaticShader::fetchModifiable), sets its phase to 'TERR' (0x54455252) and assigns LVL0 / NRM0 and per
//     layer ALP{n} / LVL{n} / NRM{n} (tags).
#ifndef SWG_CLIENT_GAME_CORE_TERRAINSHADERMANAGER_H
#define SWG_CLIENT_GAME_CORE_TERRAINSHADERMANAGER_H

#include "ClientTerrainBlend.h"
#include "Terrain.h"

#include <vector>

class Shader;
class ShaderEffect;
class Texture;

class TerrainShaderManager : public ClientTerrainBlend::Resolver
{
public:
    explicit TerrainShaderManager(const swg::terrain::Terrain &terrain);
    virtual ~TerrainShaderManager();

    virtual void getTextures(const swg::terrain::ShaderInfo &info, const void *&texture0, const void *&texture1);
    virtual const void *getOneQuarterShader();
    virtual const void *getOneHalfShader();
    virtual const void *getThreeQuarterShader();
    virtual bool getMainTexture(const void *shader, const void *&texture);
    virtual const void *getShader(const ClientTerrainBlend::Result &result);
    virtual void releaseShader(const void *shader);
    virtual void alter(float elapsedTime);

    // One blend shader cache entry (0x3c bytes in the original: the Result key without its shader slot, the shader +0x30, the use count +0x34, the idle time +0x38).
    // Public with expireBlendShaders so that the differential test can run on entries of its own.
    struct CacheEntry
    {
        ClientTerrainBlend::Result key;
        Shader *shader;
        int uses;
        float idleTime;
    };
    typedef void (*ReleaseShaderFunction)(Shader *shader);
    // The body: walks the entries; an entry with a use count of 0 collects `elapsedTime` into its idle time (stored as a float, compared as the x87 sum with
    // 5.0f); one that is idle for MORE than five seconds has its shader released (Shader::release, here `release`) and is erased (the later entries move down
    // one place and are looked at next).  An entry in use is skipped without touching its idle time.
    static void expireBlendShaders(std::vector<CacheEntry> &cache, float elapsedTime, ReleaseShaderFunction release);
    // The body: the use count of the first entry holding `shader` goes down by one (no clamp: the original does not look at the old value)
    static void releaseCachedShader(std::vector<CacheEntry> &cache, const void *shader);

    // the terrain is drawn with the DOT3 (bump mapped) blend shaders: the DOT3 graphics option, shader capability above 1.1 and memory above 374 MB
    static bool isDot3Enabled();

    // loads the textures of every family child that has none yet.  Called by the constructor; the reconstruction keeps the number of children
    // whose shader could not be loaded (those keep the default texture)
    void loadFamilyTextures();
    int getNumberOfMissingShaders() const { return m_missingShaders; }
    int getNumberOfBlendShaders() const { return static_cast<int>(m_cache.size()); }

    // ShaderInfo::familyId semantics: the info "has a shader" when its family id (byte 1 of the 3 byte record) is not 0
    static bool infoHasShader(const swg::terrain::ShaderInfo &info) { return info.familyId != 0; }

    // ShaderGroup family child choice by weight (remainder <= weight selects; x87 running sums) and ShaderInfo::getChildChoice
    static int chooseChild(const swg::terrain::ShaderFamily &family, float choice);
    static float getChildChoice(const swg::terrain::ShaderInfo &info);

private:
    TerrainShaderManager(const TerrainShaderManager &);
    TerrainShaderManager &operator=(const TerrainShaderManager &);

    const swg::terrain::Terrain &m_terrain;
    std::vector<std::vector<const Texture *> > m_texture;      // [family][child] main texture
    std::vector<std::vector<const Texture *> > m_normal;       // [family][child] normal map (the default normal map without DOT3)
    const Texture *m_defaultTexture;                           // +0x2c
    const Texture *m_defaultNormal;                            // +0x30
    const Shader *m_oneQuarter, *m_oneHalf, *m_threeQuarter;   // +0x20 .. +0x28
    const ShaderEffect *m_dot3Effect;                          // +0x34 (effect/dot3_terrain.eft: kept loaded, never read)
    Shader *m_blendShader[4];                                  // +0x10 .. +0x1c
    std::vector<CacheEntry> m_cache;                           // +0x3c .. +0x40
    int m_missingShaders;
};

#endif
