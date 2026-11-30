// PreloadedAssetManager.h -- clientGame PreloadedAssetManager: loads the assets named by the [PreloadedAssets] section of the client configuration at startup
// and keeps one reference to each until shutdown, so that they never leave the template lists' caches.
//
#ifndef SWG_CLIENT_GAME_RESIDUAL_PRELOADEDASSETMANAGER_H
#define SWG_CLIENT_GAME_RESIDUAL_PRELOADEDASSETMANAGER_H

#include <string>
#include <vector>

class PreloadedAssetManager
{
public:
    // The fourteen lists, in the order the original allocates them (and stores their addresses downwards).
    enum List
    {
        L_appearanceTemplate = 0,
        L_objectTemplate,
        L_shaderTemplate,
        L_skeletalAnimationTemplate,
        L_clientEffectTemplate,
        L_object,
        L_animationStateHierarchyTemplate,
        L_logicalAnimationTableTemplate,
        L_meshGeneratorTemplate,
        L_texture,
        L_palette,
        L_arrangementDescriptor,
        L_slotDescriptor,
        L_soundTemplate,
        L_count
    };

    // One configuration key per fetch (the loops of install, in execution order).
    enum Kind
    {
        K_shaderTemplate,
        K_appearanceTemplate,
        K_appearanceTemplateLight,
        K_objectTemplate,
        K_objectTemplateLight,
        K_skeletalAnimationTemplate,
        K_clientEffectTemplate,
        K_portalObject,
        K_animationStateHierarchyTemplate,
        K_logicalAnimationTableTemplate,
        K_meshGeneratorTemplate,
        K_texture,
        K_palette,
        K_arrangementDescriptor,
        K_slotDescriptor,
        K_soundTemplate,
        K_count
    };

    static const char *getKeyName(Kind kind);          // the string of the ConfigFile key
    static List getList(Kind kind);                    // the list the asset of this kind is stored in

    class Host
    {
    public:
        virtual ~Host() {}
        // ConfigFile::getKeyString(section, key, index, 0); false == null result
        virtual bool getKeyString(const char *section, const char *key, int index, std::string &result) = 0;
        virtual bool treeFileExists(const std::string &path) = 0;                         // TreeFile::exists
        virtual bool isAsynchronousLoaderEnabled() = 0;
        virtual void disableAsynchronousLoader() = 0;
        virtual void enableAsynchronousLoader() = 0;
        // the fetch of the kind's template list (see the table above); null == not found.  For K_portalObject: creates the Object with its PortalProperty.
        virtual void *fetch(Kind kind, const std::string &name) = 0;
        // preloadAssets (heavy = true) / preloadAssetsLight (heavy = false) of an appearance template, preloadAssets of an object template
        virtual void preloadAssets(Kind kind, void *asset, bool heavy) = 0;
        virtual void release(List list, void *asset) = 0;                                  // the release call of that list (see remove above)
    };

    static void setHost(Host *host);
    static Host *getHost();

    static void install();
    static void remove();                     // the ExitChain callback; public so the tests can run it without running the whole chain
    // the Host's fetch of a sound template (SoundTemplateList::fetch(name, 0, 0), no existence test); a found one is
    // appended to the sound template list and released by remove.  GameMusicManager::install reaches it for every sound template it reads.
    // The original dereferences the list unconditionally (it exists from install on); here nothing happens before install.
    static void addSoundTemplate(const char *fileName);

    // reconstruction-only: read access to the lists (the original keeps them private)
    static bool isInstalled();
    static int getCount(List list);
    static void *get(List list, int index);
    static void resetForTest();
};

#endif
