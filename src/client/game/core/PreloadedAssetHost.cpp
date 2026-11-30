// PreloadedAssetHost.cpp -- see PreloadedAssetHost.h.
#include "PreloadedAssetHost.h"
#include "PreloadedAssetManager.h"

#include "AnimationStateHierarchyTemplate.h"
#include "AnimationStateHierarchyTemplateList.h"
#include "AppearanceTemplate.h"
#include "AppearanceTemplateList.h"
#include "ArrangementDescriptor.h"
#include "ArrangementDescriptorList.h"
#include "AsynchronousLoader.h"
#include "ClientEffectTemplate.h"
#include "ClientEffectTemplateList.h"
#include "ConfigFile.h"
#include "CoreDiag.h"
#include "CrcStrings.h"
#include "IffSource.h"
#include "LogicalAnimationTableTemplate.h"
#include "LogicalAnimationTableTemplateList.h"
#include "MeshGeneratorTemplate.h"
#include "ObjectTemplate.h"
#include "ObjectTemplateList.h"
#include "PaletteArgbList.h"
#include "Shader.h"
#include "ShaderTemplateList.h"
#include "SkeletalAnimationTemplate.h"
#include "SlotDescriptor.h"
#include "SlotDescriptorList.h"
#include "SoundTemplate.h"
#include "SoundTemplateList.h"
#include "Texture.h"
#include "TextureList.h"

namespace
{
    class ProductionHost : public PreloadedAssetManager::Host
    {
    public:
        const ConfigFile *m_config = nullptr;

        // ConfigFile::getKeyString(section, key, index, 0): null once the index passes the last value
        bool getKeyString(const char *section, const char *key, int index, std::string &result) override
        {
            if (!m_config || index >= m_config->getKeyCount(section, key))
                return false;
            result = m_config->getKeyString(section, key, index, std::string());
            return true;
        }

        bool treeFileExists(const std::string &path) override { return IffSource::exists(path); }   // TreeFile::exists

        bool isAsynchronousLoaderEnabled() override { return AsynchronousLoader::isEnabled(); }
        void disableAsynchronousLoader() override { AsynchronousLoader::disable(); }
        void enableAsynchronousLoader() override { AsynchronousLoader::enable(); }

        void *fetch(PreloadedAssetManager::Kind kind, const std::string &name) override
        {
            switch (kind)
            {
            case PreloadedAssetManager::K_shaderTemplate:
                return const_cast<ShaderTemplate *>(ShaderTemplateList::fetch(name.c_str()));
            case PreloadedAssetManager::K_appearanceTemplate:
            case PreloadedAssetManager::K_appearanceTemplateLight:
                return const_cast<AppearanceTemplate *>(AppearanceTemplateList::fetch(name.c_str()));
            case PreloadedAssetManager::K_objectTemplate:
            case PreloadedAssetManager::K_objectTemplateLight:
                return const_cast<ObjectTemplate *>(ObjectTemplateList::fetch(name.c_str()));
            case PreloadedAssetManager::K_skeletalAnimationTemplate:
                return const_cast<SkeletalAnimationTemplate *>(SkeletalAnimationTemplateList::fetch(CrcLowerString(name.c_str())));
            case PreloadedAssetManager::K_clientEffectTemplate:
                return const_cast<ClientEffectTemplate *>(ClientEffectTemplateList::fetch(CrcLowerString(name.c_str())));
            case PreloadedAssetManager::K_portalObject:
                // new Object, new PortalProperty(object, name), addProperty, createAppearance
                // clientSinglePlayerInitializeFirstTimeObject: no [PreloadedAssets] portalObject entry in the shipped configuration
                CoreDiag::unimplementedOnce("PreloadedAssetManager::install: the portalObject entries (PortalProperty object) are not preloaded");
                return nullptr;
            case PreloadedAssetManager::K_animationStateHierarchyTemplate:
                return const_cast<AnimationStateHierarchyTemplate *>(AnimationStateHierarchyTemplateList::fetch(CrcLowerString(name.c_str())));
            case PreloadedAssetManager::K_logicalAnimationTableTemplate:
                return const_cast<LogicalAnimationTableTemplate *>(LogicalAnimationTableTemplateList::fetch(CrcLowerString(name.c_str())));
            case PreloadedAssetManager::K_meshGeneratorTemplate:
                return const_cast<MeshGeneratorTemplate *>(MeshGeneratorTemplateList::fetch(CrcLowerString(name.c_str())));
            case PreloadedAssetManager::K_texture:
                return const_cast<Texture *>(TextureList::fetch(TemporaryCrcString(name.c_str(), true)));
            case PreloadedAssetManager::K_palette:
                return PaletteArgbList::fetch(TemporaryCrcString(name.c_str(), true));
            case PreloadedAssetManager::K_arrangementDescriptor:
                return const_cast<ArrangementDescriptor *>(ArrangementDescriptorList::fetch(name));
            case PreloadedAssetManager::K_slotDescriptor:
                return const_cast<SlotDescriptor *>(SlotDescriptorList::fetch(name));
            case PreloadedAssetManager::K_soundTemplate:
                if (!SoundTemplateList::isInstalled())
                    return nullptr;
                return const_cast<SoundTemplate *>(SoundTemplateList::fetch(name.c_str(), nullptr, nullptr));
            default:
                return nullptr;
            }
        }

        void preloadAssets(PreloadedAssetManager::Kind kind, void *asset, bool heavy) override
        {
            if (kind == PreloadedAssetManager::K_objectTemplate)
                static_cast<const ObjectTemplate *>(asset)->preloadAssets();                                                   // vtable +0x0c
            else if (heavy)
                static_cast<const AppearanceTemplate *>(asset)->preloadAssets();                                               // vtable +0x0c
            else
                static_cast<const AppearanceTemplate *>(asset)->preloadAssetsLight();                                          // vtable +0x10
        }

        void release(PreloadedAssetManager::List list, void *asset) override
        {
            switch (list)
            {
            case PreloadedAssetManager::L_appearanceTemplate: AppearanceTemplateList::release(static_cast<const AppearanceTemplate *>(asset)); break;
            case PreloadedAssetManager::L_objectTemplate: static_cast<const ObjectTemplate *>(asset)->releaseReference(); break;                     // vtable +8
            case PreloadedAssetManager::L_shaderTemplate: static_cast<const ShaderTemplate *>(asset)->release(); break;
            case PreloadedAssetManager::L_logicalAnimationTableTemplate: static_cast<const LogicalAnimationTableTemplate *>(asset)->release(); break;
            case PreloadedAssetManager::L_animationStateHierarchyTemplate: static_cast<const AnimationStateHierarchyTemplate *>(asset)->release(); break;
            case PreloadedAssetManager::L_skeletalAnimationTemplate: static_cast<const SkeletalAnimationTemplate *>(asset)->release(); break;
            case PreloadedAssetManager::L_clientEffectTemplate: static_cast<const ClientEffectTemplate *>(asset)->release(); break;
            case PreloadedAssetManager::L_object: break;   // no portal object is created (see fetch)
            case PreloadedAssetManager::L_meshGeneratorTemplate: static_cast<const MeshGeneratorTemplate *>(asset)->release(); break;
            case PreloadedAssetManager::L_texture: static_cast<const Texture *>(asset)->release(); break;
            case PreloadedAssetManager::L_palette: static_cast<PaletteArgb *>(asset)->release(); break;
            case PreloadedAssetManager::L_arrangementDescriptor: static_cast<const ArrangementDescriptor *>(asset)->release(); break;
            case PreloadedAssetManager::L_slotDescriptor: static_cast<const SlotDescriptor *>(asset)->release(); break;
            case PreloadedAssetManager::L_soundTemplate: SoundTemplateList::release(static_cast<const SoundTemplate *>(asset)); break;
            default: break;
            }
        }
    };

    ProductionHost s_host;
}

void PreloadedAssetHost::install(const ConfigFile &config)
{
    s_host.m_config = &config;
    PreloadedAssetManager::setHost(&s_host);
}

void PreloadedAssetHost::addSoundTemplate(const char *fileName) { PreloadedAssetManager::addSoundTemplate(fileName); }
