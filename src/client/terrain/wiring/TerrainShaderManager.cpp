// see TerrainShaderManager.h
#include "TerrainShaderManager.h"

#include "FileName.h"
#include "ClientProceduralTerrainAppearance.h"
#include "Graphics.h"
#include "GraphicsOptionTags.h"
#include "Log.h"
#include "ShaderEffect.h"
#include "ShaderEffectList.h"
#include "ShaderTemplateList.h"
#include "StaticShader.h"
#include "Tag.h"
#include "UtilityDiag.h"
#include "X87Precision.h"
#include "ConfigClientTerrain.h"
#include "clientGraphics/Texture.h"
#include "clientGraphics/TextureList.h"

#include <cstddef>
#include <cstdio>
#include <cstring>

namespace
{
    const Tag TAG_MAIN = 0x4d41494e;   // 'MAIN'
    const Tag TAG_NRML = 0x4e524d4c;   // 'NRML' (the normal map of a family shader)
    const Tag TAG_TERR = 0x54455252;   // 'TERR'
    const Tag TAG_LVL0 = 0x4c564c30;   // 'LVL0'
    const Tag TAG_NRM0 = 0x4e524d30;   // 'NRM0'
    // the per layer tags, three per layer
    const Tag kLayerTags[9] = { 0x414c5031, 0x4c564c31, 0x4e524d31, 0x414c5032, 0x4c564c32, 0x4e524d32, 0x414c5033, 0x4c564c33, 0x4e524d33 };

    // ShaderFamily::chooseChild: the children are picked by their weights; `choice` is the 0 .. 1 value of the shader info (stored as a float
    // argument).  The machine code keeps the running sum and the remainder on the x87 stack (fld 0.0f; fadd [weight] ...; fmul [choice]; then
    // fcom [weight] / test ah, 0x41 / jnp: return when remainder <= weight, an unordered compare goes on; fsub [weight]), so every step is rounded at the
    // precision control only (X87::Rounder), and a remainder EQUAL to the weight selects that child (choice 255 / 255 picks the last child, not child 0).
    int chooseChildImpl(const swg::terrain::ShaderFamily &family, float choice)
    {
        const X87::Rounder r;
        const int count = static_cast<int>(family.children.size());
        double total = 0.0;
        for (int i = 0; i < count; ++i)
            total = r(total + static_cast<double>(family.children[static_cast<size_t>(i)].weight));
        double remaining = r(total * static_cast<double>(choice));
        for (int i = 0; i < count; ++i)
        {
            const double weight = static_cast<double>(family.children[static_cast<size_t>(i)].weight);
            if (remaining <= weight)
                return i;
            remaining = r(remaining - weight);
        }
        return 0;
    }

    // ShaderInfo::getChildChoice: byte * 0.003921568859368563 (1 / 255 as a float)
    float getChildChoiceImpl(const swg::terrain::ShaderInfo &info)
    {
        return static_cast<float>(static_cast<int>(info.childChoice)) * 0.003921568859368563f;
    }
}

int TerrainShaderManager::chooseChild(const swg::terrain::ShaderFamily &family, float choice) { return chooseChildImpl(family, choice); }
float TerrainShaderManager::getChildChoice(const swg::terrain::ShaderInfo &info) { return getChildChoiceImpl(info); }

TerrainShaderManager::TerrainShaderManager(const swg::terrain::Terrain &terrain)
: m_terrain(terrain), m_defaultTexture(nullptr), m_defaultNormal(nullptr), m_oneQuarter(nullptr), m_oneHalf(nullptr), m_threeQuarter(nullptr), m_dot3Effect(nullptr),
  m_missingShaders(0)
{
    m_defaultTexture = TextureList::fetchDefaultTexture();
    m_defaultNormal = TextureList::fetchDefaultNormalTexture();
    const std::vector<swg::terrain::ShaderFamily> &families = m_terrain.shaders();
    m_texture.resize(families.size());
    m_normal.resize(families.size());
    for (size_t f = 0; f < families.size(); ++f)
    {
        m_texture[f].assign(families[f].children.size(), nullptr);
        m_normal[f].assign(families[f].children.size(), nullptr);
    }
    m_dot3Effect = ShaderEffectList::fetch("effect/dot3_terrain.eft");        // +0x34, whatever isDot3Enabled says
    // not in the original: the log names the blend shader set the terrain is drawn with
    if (isDot3Enabled())
        Log::write("TerrainShaderManager: DOT3 terrain shaders enabled (effect/dot3_terrain.eft, shader/terrain_dot3_blend0..3.sht, normal maps 'NRML')");
    else
        Log::write("TerrainShaderManager: DOT3 terrain shaders not enabled (shader/terrain_blend0..3.sht)");

    m_oneQuarter = ShaderTemplateList::fetchShader("shader/blnd_onequarter.sht");
    m_oneHalf = ShaderTemplateList::fetchShader("shader/blnd_onehalf.sht");
    m_threeQuarter = ShaderTemplateList::fetchShader("shader/blnd_threequarter.sht");
    for (int i = 0; i < 4; ++i)
    {
        char name[64];
        _snprintf(name, sizeof(name) - 1, "shader/terrain_%sblend%i.sht", isDot3Enabled() ? "dot3_" : "", i);      // picks or the empty string
        name[sizeof(name) - 1] = 0;
        m_blendShader[i] = ShaderTemplateList::fetchModifiableShader(name);
        // StaticShader::setObeysLightScale (+0x12) -- [ClientTerrain] enableLightScaling
        if (m_blendShader[i] && m_blendShader[i]->getStaticShader())
            m_blendShader[i]->getStaticShader()->setObeysLightScale(ConfigClientTerrain::getEnableLightScaling());
    }
    loadFamilyTextures();
}

// the DOT3 graphics option (GraphicsOptionTags::get), a shader capability above 0x100 (Graphics::getShaderCapability) and a memory manager
// limit above 0x176 megabytes
bool TerrainShaderManager::isDot3Enabled()
{
    return ClientProceduralTerrainAppearance::isDot3Enabled(GraphicsOptionTags::get(TAG_STR("DOT3")), Graphics::getShaderCapability(),
                                                            ClientProceduralTerrainAppearance::getSystemMemoryMegabytes());
}

TerrainShaderManager::~TerrainShaderManager()
{
    for (size_t i = 0; i < m_cache.size(); ++i)
        if (m_cache[i].shader)
            m_cache[i].shader->release();
    for (int i = 0; i < 4; ++i)
        if (m_blendShader[i])
            m_blendShader[i]->release();
    for (size_t f = 0; f < m_texture.size(); ++f)
        for (size_t c = 0; c < m_texture[f].size(); ++c)
        {
            if (m_texture[f][c])
                m_texture[f][c]->release();
            if (m_normal[f][c])
                m_normal[f][c]->release();
        }
    if (m_oneQuarter) m_oneQuarter->release();
    if (m_oneHalf) m_oneHalf->release();
    if (m_threeQuarter) m_threeQuarter->release();
    if (m_defaultTexture) m_defaultTexture->release();
    if (m_defaultNormal) m_defaultNormal->release();
    if (m_dot3Effect)
    {
        m_dot3Effect->release();
        m_dot3Effect = nullptr;
    }
}

void TerrainShaderManager::loadFamilyTextures()
{
    const std::vector<swg::terrain::ShaderFamily> &families = m_terrain.shaders();
    for (size_t f = 0; f < families.size(); ++f)
    {
        for (size_t c = 0; c < families[f].children.size(); ++c)
        {
            if (m_texture[f][c])
                continue;
            const FileName name(FileName::P_shader, families[f].children[c].shader.c_str());
            const Shader *shader = ShaderTemplateList::fetchShader(name.getString());
            const Texture *main = nullptr;
            if (shader && shader->getStaticShader() && shader->getStaticShader()->getTexture(TAG_MAIN, main) && main)
            {
                main->fetch();
                m_texture[f][c] = main;
            }
            else
            {
                ++m_missingShaders;
                Log::write("TerrainShaderManager: family %d child %d shader '%s' has no MAIN texture; the default texture is used", families[f].id, static_cast<int>(c), name.getString());
                m_defaultTexture->fetch();
                m_texture[f][c] = m_defaultTexture;
            }
            // without DOT3 leaves the normal map slot (+4 of the pair) at 0; the DOT3 branch fetches 'NRML' (falling back to this+0x30, the default normal map)
            if (isDot3Enabled())
            {
                const Texture *normal = nullptr;
                if (!(shader && shader->getStaticShader() && shader->getStaticShader()->getTexture(TAG_NRML, normal) && normal))
                    normal = m_defaultNormal;
                normal->fetch();
                m_normal[f][c] = normal;
            }
            if (shader)
                shader->release();
        }
    }
}

void TerrainShaderManager::getTextures(const swg::terrain::ShaderInfo &info, const void *&texture0, const void *&texture1)
{
    texture0 = nullptr;
    texture1 = nullptr;
    if (!infoHasShader(info))
    {
        texture0 = m_defaultTexture;
        if (isDot3Enabled())
            texture1 = m_defaultNormal;                              // +0x30
        return;
    }
    const size_t family = info.priority;
    if (family >= m_texture.size() || m_texture[family].empty())
    {
        texture0 = m_defaultTexture;
        return;
    }
    // ConfigClientTerrain::shaderGroupUseFirstChildOnly is applied by ClientTerrainBlend::select (it zeroes the child choice)
    const int child = chooseChildImpl(m_terrain.shaders()[family], getChildChoiceImpl(info));
    texture0 = m_texture[family][static_cast<size_t>(child)];
    texture1 = m_normal[family][static_cast<size_t>(child)];
}

const void *TerrainShaderManager::getOneQuarterShader() { return m_oneQuarter; }
const void *TerrainShaderManager::getOneHalfShader() { return m_oneHalf; }
const void *TerrainShaderManager::getThreeQuarterShader() { return m_threeQuarter; }

bool TerrainShaderManager::getMainTexture(const void *shader, const void *&texture)
{
    const Shader *s = static_cast<const Shader *>(shader);
    const Texture *main = nullptr;
    if (!s || !s->getStaticShader() || !s->getStaticShader()->getTexture(TAG_MAIN, main))
        return false;
    texture = main;
    return true;
}

const void *TerrainShaderManager::getShader(const ClientTerrainBlend::Result &result)
{
    for (size_t i = 0; i < m_cache.size(); ++i)
    {
        CacheEntry &entry = m_cache[i];
        if (entry.key.layerCount != result.layerCount || entry.key.texture0 != result.texture0 || entry.key.texture1 != result.texture1)
            continue;
        bool same = true;
        for (int layer = 0; layer < result.layerCount && same; ++layer)
            same = entry.key.layerTexture0[layer] == result.layerTexture0[layer] && entry.key.layerTexture1[layer] == result.layerTexture1[layer] &&
                   entry.key.layerMask[layer] == result.layerMask[layer];
        if (same)
        {
            ++entry.uses;                                                                   // +0x34 += 1, +0x38 := 0.0
            entry.idleTime = 0.0f;
            return entry.shader;
        }
    }

    Shader *const shader = m_blendShader[result.layerCount < 0 ? 0 : (result.layerCount > 3 ? 3 : result.layerCount)];
    StaticShader *modifiable = nullptr;
    if (shader && shader->getStaticShader())
        modifiable = shader->getStaticShader()->fetchModifiable();
    if (!modifiable)
    {
        UtilityDiag::unimplemented("TerrainShaderManager::getShader: the terrain blend shader could not be created");
        return nullptr;
    }
    modifiable->setPhaseTag(TAG_TERR);
    modifiable->setTexture(TAG_LVL0, *static_cast<const Texture *>(result.texture0));
    const bool dot3 = isDot3Enabled();
    if (dot3)
        modifiable->setTexture(TAG_NRM0, *static_cast<const Texture *>(result.texture1));
    for (int layer = 0; layer < result.layerCount; ++layer)
    {
        modifiable->setTexture(kLayerTags[layer * 3 + 0], *static_cast<const Texture *>(result.layerMask[layer]));
        modifiable->setTexture(kLayerTags[layer * 3 + 1], *static_cast<const Texture *>(result.layerTexture0[layer]));
        if (dot3)
            modifiable->setTexture(kLayerTags[layer * 3 + 2], *static_cast<const Texture *>(result.layerTexture1[layer]));
    }

    CacheEntry entry;
    entry.key = result;
    entry.shader = modifiable;
    entry.uses = 1;
    entry.idleTime = 0.0f;
    m_cache.push_back(entry);
    return modifiable;
}

void TerrainShaderManager::releaseShader(const void *shader) { releaseCachedShader(m_cache, shader); }

void TerrainShaderManager::releaseCachedShader(std::vector<CacheEntry> &cache, const void *shader)
{
    for (size_t i = 0; i < cache.size(); ++i)
        if (cache[i].shader == shader)
        {
            --cache[i].uses;
            return;
        }
}

namespace
{
    void releaseBlendShader(Shader *shader)
    {
        if (shader)
            shader->release();
    }
}

void TerrainShaderManager::alter(float elapsedTime) { expireBlendShaders(m_cache, elapsedTime, &releaseBlendShader); }

void TerrainShaderManager::expireBlendShaders(std::vector<CacheEntry> &cache, float elapsedTime, ReleaseShaderFunction release)
{
    // fld elapsedTime; fadd [entry + 0x38]; fst [entry + 0x38]; fcomp 5.0f; test ah, 0x41; jne keep: the comparison uses the register (the precision control rounds the
    // sum, the stored float is rounded again) and keeps the entry for "less", "equal" and "unordered"
    const X87::Rounder rd;
    size_t index = 0;
    while (index < cache.size())
    {
        CacheEntry &entry = cache[index];
        bool keep = entry.uses != 0;
        if (!keep)
        {
            const double sum = rd(static_cast<double>(elapsedTime) + static_cast<double>(entry.idleTime));
            entry.idleTime = static_cast<float>(sum);
            keep = !(sum > 5.0);
        }
        if (keep)
        {
            ++index;
            continue;
        }
        release(entry.shader);
        entry.shader = nullptr;
        cache.erase(cache.begin() + static_cast<std::ptrdiff_t>(index));                  // rep movsd: the later entries move down, the same index is looked at next
    }
}
