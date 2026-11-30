// ClientProceduralTerrainAppearanceTemplate, see ClientTerrainAppearanceTemplate.h
#include "ClientTerrainAppearanceTemplate.h"

#include "AppearanceTemplateList.h"
#include "ClientProceduralTerrainAppearance.h"
#include "ExitChain.h"
#include "FileName.h"
#include "Iff.h"
#include "Shader.h"
#include "ShaderTemplateList.h"
#include "Tag.h"
#include "Terrain.h"

// the preload manager: the appearance templates of the flora group, the shader templates of the shader group and of the radial group
class ClientProceduralTerrainAppearanceTemplate::PreloadManager
{
public:
    explicit PreloadManager(const ProceduralTerrainAppearanceTemplate &appearanceTemplate)
    {
        const swg::terrain::Terrain &terrain = appearanceTemplate.getTerrain();
        // the shader group's families: every child's shader, FileName type 0xb (shader/)
        const std::vector<swg::terrain::ShaderFamily> &shaderFamilies = terrain.shaders();
        for (size_t f = 0; f < shaderFamilies.size(); ++f)
            for (size_t c = 0; c < shaderFamilies[f].children.size(); ++c)
            {
                const FileName name(FileName::P_shader, shaderFamilies[f].children[c].shader.c_str());
                m_shaders.push_back(ShaderTemplateList::fetch(name.getString()));
            }
        // the flora group's families: every child's appearance, FileName type 4 (appearance/), preloaded after the fetch
        const std::vector<swg::terrain::FloraFamily> &floraFamilies = terrain.flora();
        for (size_t f = 0; f < floraFamilies.size(); ++f)
            for (size_t c = 0; c < floraFamilies[f].children.size(); ++c)
            {
                const FileName name(FileName::P_appearance, floraFamilies[f].children[c].appearance.c_str(), nullptr);
                const AppearanceTemplate *fetched = AppearanceTemplateList::fetch(name.getString());
                if (fetched)
                    fetched->preloadAssets();
                m_appearances.push_back(fetched);
            }
        // the radial group's families: every child's shader
        const std::vector<swg::terrain::RadialFamily> &radialFamilies = terrain.radials();
        for (size_t f = 0; f < radialFamilies.size(); ++f)
            for (size_t c = 0; c < radialFamilies[f].children.size(); ++c)
            {
                const FileName name(FileName::P_shader, radialFamilies[f].children[c].shader.c_str());
                m_shaders.push_back(ShaderTemplateList::fetch(name.getString()));
            }
    }

    ~PreloadManager()
    {
        for (size_t i = 0; i < m_appearances.size(); ++i)
            if (m_appearances[i])
                AppearanceTemplateList::release(m_appearances[i]);
        for (size_t i = 0; i < m_shaders.size(); ++i)
            if (m_shaders[i])
                m_shaders[i]->release();
    }

    int getShaderCount() const { return static_cast<int>(m_shaders.size()); }
    int getAppearanceCount() const { return static_cast<int>(m_appearances.size()); }

private:
    PreloadManager(const PreloadManager &);
    PreloadManager &operator=(const PreloadManager &);

    std::vector<const AppearanceTemplate *> m_appearances;     // +0
    std::vector<const ShaderTemplate *> m_shaders;             // +0xc
};

void ClientProceduralTerrainAppearanceTemplate::install()
{
    AppearanceTemplateList::assignBinding(TAG_STR("MPTA"), &ClientProceduralTerrainAppearanceTemplate::create);
    AppearanceTemplateList::assignBinding(TAG_STR("PTAT"), &ClientProceduralTerrainAppearanceTemplate::create);
    ExitChain::add(&ClientProceduralTerrainAppearanceTemplate::remove, "ClientProceduralTerrainAppearanceTemplate::remove", 0, false);
}

void ClientProceduralTerrainAppearanceTemplate::remove() {}

// the template is created from the image of the file and preloads at once
AppearanceTemplate *ClientProceduralTerrainAppearanceTemplate::create(const char *fileName, Iff *iff)
{
    ClientProceduralTerrainAppearanceTemplate *created = new ClientProceduralTerrainAppearanceTemplate(fileName, iff->getData());
    created->preloadAssets();
    return created;
}

ClientProceduralTerrainAppearanceTemplate::ClientProceduralTerrainAppearanceTemplate(const char *name, const std::vector<uint8_t> &fileImage)
    : ProceduralTerrainAppearanceTemplate(name, fileImage),
      m_preloadManager(nullptr)
{
}

ClientProceduralTerrainAppearanceTemplate::~ClientProceduralTerrainAppearanceTemplate()
{
    delete m_preloadManager;
    m_preloadManager = nullptr;
}

// new ClientProceduralTerrainAppearance(this) -- whose constructor always starts the chunk worker thread (getCreateAppearanceOptions: the
// worker thread unless the deterministic walk replay asked for the inline pump)
Appearance *ClientProceduralTerrainAppearanceTemplate::createAppearance() const
{
    return new ClientProceduralTerrainAppearance(this, nullptr, ClientProceduralTerrainAppearance::getCreateAppearanceOptions());
}

void ClientProceduralTerrainAppearanceTemplate::preloadAssets() const
{
    ProceduralTerrainAppearanceTemplate::preloadAssets();
    if (!m_preloadManager)
        m_preloadManager = new PreloadManager(*this);
}

void ClientProceduralTerrainAppearanceTemplate::garbageCollect() const
{
    ProceduralTerrainAppearanceTemplate::garbageCollect();
    delete m_preloadManager;
    m_preloadManager = nullptr;
}

int ClientProceduralTerrainAppearanceTemplate::getPreloadedShaderCount() const { return m_preloadManager ? m_preloadManager->getShaderCount() : 0; }
int ClientProceduralTerrainAppearanceTemplate::getPreloadedAppearanceCount() const { return m_preloadManager ? m_preloadManager->getAppearanceCount() : 0; }
