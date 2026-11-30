// SpacePreloadedAssetManager.cpp -- see SpacePreloadedAssetManager.h.
#include "SpacePreloadedAssetManager.h"

#include "AppearanceTemplate.h"
#include "AppearanceTemplateList.h"
#include "ClientEffectTemplate.h"
#include "ClientEffectTemplateList.h"
#include "CrcStrings.h"
#include "DebugFlags.h"
#include "ExitChain.h"
#include "Iff.h"
#include "IffSource.h"
#include "PerformanceTimer.h"
#include "SoundTemplate.h"
#include "SoundTemplateList.h"
#include "SpaceManagersExternals.h"
#include "Tag.h"

#include <cstring>
#include <vector>

namespace
{
    enum AssetType { T_appearanceTemplate, T_clientEffectTemplate, T_portalPropertyTemplate, T_soundTemplate };

    class Asset
    {
    public:
        Asset(AssetType type, const char *name) : m_type(type), m_name(name, true), m_template(0) {}

        void fetch()
        {
            if (m_template)
                return;
            switch (m_type)
            {
            case T_appearanceTemplate:
            {
                const AppearanceTemplate *const appearanceTemplate = AppearanceTemplateList::fetch(m_name.getString());
                if (appearanceTemplate)
                    appearanceTemplate->preloadAssets();
                m_template = appearanceTemplate;
                break;
            }
            case T_clientEffectTemplate:
                m_template = ClientEffectTemplateList::fetch(CrcLowerString(m_name.getString()));
                break;
            case T_portalPropertyTemplate:
                m_template = SpaceManagersExternals::hooks().fetchPortalPropertyTemplate(m_name);   // fetch + preloadAssets
                break;
            case T_soundTemplate:
                m_template = SoundTemplateList::fetch(m_name.getString(), 0, 0);
                break;
            }
        }

        void release()
        {
            if (!m_template)
                return;
            switch (m_type)
            {
            case T_appearanceTemplate:
                AppearanceTemplateList::release(static_cast<const AppearanceTemplate *>(m_template));
                break;
            case T_clientEffectTemplate:
                static_cast<const ClientEffectTemplate *>(m_template)->release();
                break;
            case T_portalPropertyTemplate:
                SpaceManagersExternals::hooks().releasePortalPropertyTemplate(m_template);
                break;
            case T_soundTemplate:
                SoundTemplateList::release(static_cast<const SoundTemplate *>(m_template));
                break;
            }
            m_template = 0;
        }

        bool hasTemplate() const { return m_template != 0; }
        const char *getName() const { return m_name.getString(); }   // new code: for getAssetName

    private:
        Asset(const Asset &);
        Asset &operator=(const Asset &);

        const AssetType m_type;            // +0
        PersistentCrcString m_name;        // +4
        const void *m_template;            // +0x14
    };

    std::vector<Asset *> s_assetList;
    bool s_logSpacePreloadedAssetManager = false;
    bool s_loaded = false;
    int s_numberOfAssetsLoaded = 0;

    void loadType(Iff &iff, Tag tag, AssetType type)
    {
        iff.enterForm(tag);
        iff.enterChunk(TAG_STR("0000"));
        while (iff.getChunkLengthLeft() != 0)
        {
            const std::string fileName = iff.read_string();
            if (IffSource::exists(fileName))   // TreeFile::exists
                s_assetList.push_back(new Asset(type, fileName.c_str()));
        }
        iff.exitChunk();
        iff.exitForm();
    }
}

void SpacePreloadedAssetManager::install()
{
    if (!SpaceManagersExternals::hooks().getPreloadWorldSnapshot())
        return;

    DebugFlags::registerFlag(s_logSpacePreloadedAssetManager, "ClientGame/SpacePreloadedAssetManager", "debugReport");

    Iff iff;
    if (IffSource::open("misc/space_preload.iff", iff, true))
    {
        if (iff.enterForm(TAG(S, P, A, M)))
        {
            if (iff.enterForm(TAG_STR("0000")))
            {
                loadType(iff, TAG(A, P, P, E), T_appearanceTemplate);
                loadType(iff, TAG(C, L, I, E), T_clientEffectTemplate);
                loadType(iff, TAG(P, O, R, T), T_portalPropertyTemplate);
                loadType(iff, TAG(S, O, U, N), T_soundTemplate);
                iff.exitForm();
            }
            iff.exitForm();
        }
    }

    ExitChain::add(&SpacePreloadedAssetManager::remove, "SpacePreloadedAssetManagerNamespace::remove");
}

void SpacePreloadedAssetManager::remove()
{
    s_loaded = false;
    for (size_t i = 0; i < s_assetList.size(); ++i)
    {
        s_assetList[i]->release();
        delete s_assetList[i];
    }
    s_assetList.clear();
    DebugFlags::unregisterFlag(s_logSpacePreloadedAssetManager);
}

void SpacePreloadedAssetManager::load(const char *fileName)
{
    const bool isSpace = std::strstr(fileName, "space_") != 0;

    if (isSpace)
    {
        if (!s_loaded)
        {
            s_loaded = true;
            s_numberOfAssetsLoaded = 0;
            preloadSomeAssets();
        }
    }
    else
    {
        for (size_t i = 0; i < s_assetList.size(); ++i)
            s_assetList[i]->release();
        s_loaded = false;
    }
}

void SpacePreloadedAssetManager::preloadSomeAssets()
{
    PerformanceTimer preloadTimer;
    preloadTimer.start();

    while (s_numberOfAssetsLoaded < static_cast<int>(s_assetList.size()))
    {
        // PerformanceTimer::getSplitTime: the time since start without stopping the timer
        preloadTimer.stop();
        if (preloadTimer.getElapsedTime() >= 1.0f)
            break;
        s_assetList[static_cast<size_t>(s_numberOfAssetsLoaded)]->fetch();
        ++s_numberOfAssetsLoaded;
    }
}

int SpacePreloadedAssetManager::getLoadingPercent()
{
    if (s_assetList.empty())
        return 100;
    return (s_numberOfAssetsLoaded * 100) / static_cast<int>(s_assetList.size());
}

bool SpacePreloadedAssetManager::donePreloading()
{
    return static_cast<unsigned int>(s_numberOfAssetsLoaded) >= s_assetList.size();
}

int SpacePreloadedAssetManager::getAssetCount() { return static_cast<int>(s_assetList.size()); }
const char *SpacePreloadedAssetManager::getAssetName(int index)
{
    return index >= 0 && index < static_cast<int>(s_assetList.size()) ? s_assetList[static_cast<size_t>(index)]->getName() : nullptr;
}
int SpacePreloadedAssetManager::getNumberOfAssetsLoaded() { return s_numberOfAssetsLoaded; }
bool SpacePreloadedAssetManager::isLoaded() { return s_loaded; }

int SpacePreloadedAssetManager::getFetchedAssetCount()
{
    int count = 0;
    for (size_t i = 0; i < s_assetList.size(); ++i)
        if (s_assetList[i]->hasTemplate())
            ++count;
    return count;
}
