// PreloadedAssetManager.cpp -- see PreloadedAssetManager.h (install, remove).
#include "PreloadedAssetManager.h"

#include "ExitChain.h"
#include "InstallTimer.h"

namespace
{
    struct KindInfo
    {
        const char *key;
        PreloadedAssetManager::List list;
    };

    // indexed by PreloadedAssetManager::Kind, which is the execution order of the loops
    const KindInfo s_kindInfo[PreloadedAssetManager::K_count] = {
        { "shaderTemplate", PreloadedAssetManager::L_shaderTemplate },
        { "appearanceTemplate", PreloadedAssetManager::L_appearanceTemplate },
        { "appearanceTemplateLight", PreloadedAssetManager::L_appearanceTemplate },
        { "objectTemplate", PreloadedAssetManager::L_objectTemplate },
        { "objectTemplateLight", PreloadedAssetManager::L_objectTemplate },
        { "skeletalAnimationTemplate", PreloadedAssetManager::L_skeletalAnimationTemplate },
        { "clientEffectTemplate", PreloadedAssetManager::L_clientEffectTemplate },
        { "portalObject", PreloadedAssetManager::L_object },
        { "animationStateHierarchyTemplate", PreloadedAssetManager::L_animationStateHierarchyTemplate },
        { "logicalAnimationTableTemplate", PreloadedAssetManager::L_logicalAnimationTableTemplate },
        { "meshGeneratorTemplate", PreloadedAssetManager::L_meshGeneratorTemplate },
        { "texture", PreloadedAssetManager::L_texture },
        { "palette", PreloadedAssetManager::L_palette },
        { "arrangementDescriptor", PreloadedAssetManager::L_arrangementDescriptor },
        { "slotDescriptor", PreloadedAssetManager::L_slotDescriptor },
        { "soundTemplate", PreloadedAssetManager::L_soundTemplate },
    };

    const char *const cms_section = "PreloadedAssets";

    // remove order
    const PreloadedAssetManager::List s_removeOrder[PreloadedAssetManager::L_count] = {
        PreloadedAssetManager::L_appearanceTemplate,
        PreloadedAssetManager::L_objectTemplate,
        PreloadedAssetManager::L_shaderTemplate,
        PreloadedAssetManager::L_logicalAnimationTableTemplate,
        PreloadedAssetManager::L_animationStateHierarchyTemplate,
        PreloadedAssetManager::L_skeletalAnimationTemplate,
        PreloadedAssetManager::L_clientEffectTemplate,
        PreloadedAssetManager::L_object,
        PreloadedAssetManager::L_meshGeneratorTemplate,
        PreloadedAssetManager::L_texture,
        PreloadedAssetManager::L_palette,
        PreloadedAssetManager::L_arrangementDescriptor,
        PreloadedAssetManager::L_slotDescriptor,
        PreloadedAssetManager::L_soundTemplate,
    };

    bool s_installed = false;
    std::vector<void *> *s_lists[PreloadedAssetManager::L_count] = {};
    PreloadedAssetManager::Host *s_host = nullptr;

    // one loop of install: every PreloadedAssets entry of the kind, in order
    void preload(PreloadedAssetManager::Host &host, PreloadedAssetManager::Kind const kind)
    {
        std::vector<void *> &list = *s_lists[s_kindInfo[kind].list];
        int index = 0;
        std::string name;
        while (host.getKeyString(cms_section, s_kindInfo[kind].key, index, name))
        {
            if (host.treeFileExists(name))
            {
                void *const asset = host.fetch(kind, name);
                if (asset)
                {
                    if (kind == PreloadedAssetManager::K_appearanceTemplate)
                        host.preloadAssets(kind, asset, true);              // preloadAssets
                    else if (kind == PreloadedAssetManager::K_appearanceTemplateLight)
                        host.preloadAssets(kind, asset, false);             // preloadAssetsLight
                    else if (kind == PreloadedAssetManager::K_objectTemplate)
                        host.preloadAssets(kind, asset, true);              // preloadAssets
                    list.push_back(asset);
                }
            }
            ++index;
        }
    }
}

const char *PreloadedAssetManager::getKeyName(Kind const kind) { return s_kindInfo[kind].key; }
PreloadedAssetManager::List PreloadedAssetManager::getList(Kind const kind) { return s_kindInfo[kind].list; }

void PreloadedAssetManager::setHost(Host *host) { s_host = host; }
PreloadedAssetManager::Host *PreloadedAssetManager::getHost() { return s_host; }

void PreloadedAssetManager::install()
{
    InstallTimer const installTimer("PreloadedAssetManager::install");

    s_installed = true;
    for (int i = 0; i < L_count; ++i)
        s_lists[i] = new std::vector<void *>;

    if (s_host)
    {
        Host &host = *s_host;
        bool const asynchronousLoaderEnabled = host.isAsynchronousLoaderEnabled();
        host.disableAsynchronousLoader();

        for (int kind = 0; kind < K_count; ++kind)
            preload(host, static_cast<Kind>(kind));

        if (asynchronousLoaderEnabled)
            host.enableAsynchronousLoader();
    }

    ExitChain::add(PreloadedAssetManager::remove, "PreloadedAssetManager::remove", 0, false);
}

void PreloadedAssetManager::remove()
{
    s_installed = false;
    for (int i = 0; i < L_count; ++i)
    {
        List const list = s_removeOrder[i];
        std::vector<void *> *const assets = s_lists[list];
        if (assets)
        {
            if (s_host)
                for (size_t j = 0; j < assets->size(); ++j)
                    s_host->release(list, (*assets)[j]);
            delete assets;
        }
        s_lists[list] = nullptr;
    }
}

void PreloadedAssetManager::addSoundTemplate(const char *fileName)
{
    std::vector<void *> *const list = s_lists[L_soundTemplate];
    if (!list || !s_host)
        return;
    void *const soundTemplate = s_host->fetch(K_soundTemplate, fileName);
    if (soundTemplate)
        list->push_back(soundTemplate);
}

bool PreloadedAssetManager::isInstalled() { return s_installed; }

int PreloadedAssetManager::getCount(List const list)
{
    return s_lists[list] ? static_cast<int>(s_lists[list]->size()) : 0;
}

void *PreloadedAssetManager::get(List const list, int const index)
{
    if (!s_lists[list] || index < 0 || index >= static_cast<int>(s_lists[list]->size()))
        return nullptr;
    return (*s_lists[list])[static_cast<size_t>(index)];
}

void PreloadedAssetManager::resetForTest()
{
    for (int i = 0; i < L_count; ++i)
    {
        delete s_lists[i];
        s_lists[i] = nullptr;
    }
    s_installed = false;
    s_host = nullptr;
}
