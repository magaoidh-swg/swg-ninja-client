// ResourceIconManager.h -- maps resource classes / resource types to their 2D icon (sprite appearance "appearance/ui_res_<class>.spr").
//
//
// RECONSTRUCTION SEAM: the engine pieces this class touches (TreeFile, AppearanceTemplateList, Appearance/SpriteAppearance/StaticShader/Texture,
// Object + Watcher, AsynchronousLoader) belong to other packages.  They are reached through IconAssetProvider; the integrator installs one that
// forwards to the real classes.  All decision logic (caching, class fallback, warnings) is reconstructed here and tested with a fake provider.
#ifndef SWG_CLIENT_GAME_CRAFTING_RESOURCEICONMANAGER_H
#define SWG_CLIENT_GAME_CRAFTING_RESOURCEICONMANAGER_H

#include "NetworkId.h"

#include <string>

class IconAssetProvider
{
public:
    // result of looking for the MAIN texture of a sprite appearance
    enum TextureStatus
    {
        TS_ok,               // *texture set (and already fetch()ed by the provider)
        TS_notSprite,        // dynamic_cast<SpriteAppearance *> failed  -> Warning
        TS_noShader,         // sprite has no shader  -> Warning
        TS_noMainTexture,    // StaticShader without MAIN texture  -> Warning
        TS_notStaticShader   // shader is not a StaticShader                  -> no warning, no texture
    };

    virtual ~IconAssetProvider() {}
    virtual bool treeFileExists(const std::string &fileName) = 0;                                 // TreeFile::exists
    virtual const void *fetchAppearanceTemplate(const std::string &fileName) = 0;                 // AppearanceTemplateList::fetch; null on failure
    virtual std::string getAppearanceTemplateName(const void *appearanceTemplate) = 0;            // AppearanceTemplate::getName
    virtual void releaseAppearanceTemplate(const void *appearanceTemplate) = 0;                   // AppearanceTemplateList::release
    virtual bool isAsynchronousLoaderEnabled() = 0;
    virtual void disableAsynchronousLoader() = 0;
    virtual void enableAsynchronousLoader() = 0;
    virtual void *createAppearance(const void *appearanceTemplate) = 0;                            // AppearanceTemplate::createAppearance (vtable +4)
    virtual void destroyAppearance(void *appearance) = 0;
    virtual void *createObjectWithAppearance(void *appearance) = 0;                                // new Object; setAppearance(appearance)
    virtual void destroyObject(void *object) = 0;                                                  // virtual deleting dtor (vtable slot 0)
    virtual bool isObjectAlive(void *object) = 0;                                                  // false once the Watcher<Object> was cleared by an outside delete
    virtual TextureStatus getMainTexture(void *appearance, const void *&texture) = 0;              // see fetchTextureForClass
    virtual std::string getAppearanceTemplateNameOf(void *appearance) = 0;                         // appearance->getAppearanceTemplate()->getName()
};

class ResourceIconManager
{
public:
    typedef bool (*FindTypeParentFunction)(const NetworkId &typeId, std::string &parentClassName);   // ResourceTypeManager::findTypeParent

    static void setAssetProvider(IconAssetProvider *provider);              // reconstruction seam (not in the original)
    static void setTypeParentLookup(FindTypeParentFunction function);       // reconstruction seam

    static void install();
    static void remove();                                                   // = reset()
    static void reset();

    static const void *fetchAppearanceTemplateForClass(const std::string &name, std::string &resourceClassFound);
    static void *createAppearanceForClass(const std::string &name);
    static void *getObjectForClass(const std::string &name);
    static void *getObjectForType(const NetworkId &id);
    static const void *fetchTextureForClass(const std::string &name);
    static const void *fetchTextureForType(const NetworkId &id);

    // test support
    static size_t getCachedIconCount();
    static bool getCachedIcon(const std::string &name, std::string &templateName, std::string &resourceClass);
};

#endif
