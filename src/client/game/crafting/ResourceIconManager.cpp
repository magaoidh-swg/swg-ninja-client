// ResourceIconManager.cpp -- see ResourceIconManager.h.
#include "ResourceIconManager.h"

#include "Fatal.h"
#include "ResourceClassObject.h"
#include "Universe.h"

#include <map>
#include <set>

namespace
{
    struct AppearanceInfo                                                   // node value, key at +0x10
    {
        std::string appearanceTemplateName;                                 // +0x1c
        std::string resourceClass;                                          // +0x28
        void *object;                                                       // +0x34 Watcher<Object>
        AppearanceInfo() : object(0) {}
    };

    typedef std::map<std::string, AppearanceInfo> ResourceIconMap;
    ResourceIconMap s_icons;
    IconAssetProvider *s_provider = 0;
    ResourceIconManager::FindTypeParentFunction s_findTypeParent = 0;

    // watcher semantics: an object destroyed elsewhere reads as null
    void *liveObject(const AppearanceInfo &info)
    {
        if (info.object && s_provider && !s_provider->isObjectAlive(info.object))
            return 0;
        return info.object;
    }

    bool providerMissing(const char *where)
    {
        if (s_provider)
            return false;
        Warning("%s: UNIMPLEMENTED -- no IconAssetProvider installed (engine TreeFile/AppearanceTemplateList binding pending)", where);
        return true;
    }
}

void ResourceIconManager::setAssetProvider(IconAssetProvider *provider)
{
    s_provider = provider;
}

void ResourceIconManager::setTypeParentLookup(FindTypeParentFunction function)
{
    s_findTypeParent = function;
}

void ResourceIconManager::install()
{
}

void ResourceIconManager::remove()
{
    reset();
}

void ResourceIconManager::reset()
{
    std::set<void *> objects;
    for (ResourceIconMap::iterator it = s_icons.begin(); it != s_icons.end(); ++it)
    {
        AppearanceInfo &info = it->second;
        void *const object = liveObject(info);
        objects.insert(object);                 // (the original inserts the raw watcher pointer, null included, and deletes non-null ones)
        info.object = 0;
    }
    for (std::set<void *>::iterator it = objects.begin(); it != objects.end(); ++it)
        if (*it && s_provider)
            s_provider->destroyObject(*it);
}

const void *ResourceIconManager::fetchAppearanceTemplateForClass(const std::string &name, std::string &resourceClassFound)
{
    if (providerMissing("ResourceIconManager::fetchAppearanceTemplateForClass"))
        return 0;

    resourceClassFound = name;

    std::string filename;
    const ResourceIconMap::iterator it = s_icons.find(name);
    if (it != s_icons.end())
    {
        filename = it->second.appearanceTemplateName;
        resourceClassFound = it->second.resourceClass;
    }
    else
        filename = "appearance/ui_res_" + name + ".spr";

    const void *at = 0;
    if (s_provider->treeFileExists(filename))
        at = s_provider->fetchAppearanceTemplate(filename);

    if (at == 0)
    {
        const ResourceClassObject *const rclass = Universe::getInstance().getResourceClassByName(name);
        if (!rclass)
        {
            Warning("ResourceIconManager request for resouce class [%s] does not exist, using inorganic", name.c_str());

            at = fetchAppearanceTemplateForClass("inorganic", resourceClassFound);
            if (at)
            {
                AppearanceInfo info;
                info.appearanceTemplateName = s_provider->getAppearanceTemplateName(at);
                info.resourceClass = resourceClassFound;
                s_icons[name] = info;
            }
        }
        else
        {
            const ResourceClassObject *const parentClass = rclass->getParent();
            if (parentClass)
            {
                at = fetchAppearanceTemplateForClass(parentClass->getResourceClassName(), resourceClassFound);
                if (at)
                {
                    AppearanceInfo info;
                    info.appearanceTemplateName = s_provider->getAppearanceTemplateName(at);
                    info.resourceClass = resourceClassFound;
                    s_icons[name] = info;
                }
            }
        }
    }
    else if (it == s_icons.end())
    {
        AppearanceInfo info;
        info.appearanceTemplateName = s_provider->getAppearanceTemplateName(at);
        info.resourceClass = name;
        s_icons[name] = info;
    }

    if (!at)
        Warning("ResourceIconManager failed to load icon for [%s]", name.c_str());
    return at;
}

void *ResourceIconManager::createAppearanceForClass(const std::string &name)
{
    std::string resourceClassFound;
    const void *const at = fetchAppearanceTemplateForClass(name, resourceClassFound);
    if (!at)
        return 0;

    const bool asynchronousLoaderEnabled = s_provider->isAsynchronousLoaderEnabled();
    s_provider->disableAsynchronousLoader();
    void *const appearance = s_provider->createAppearance(at);
    s_provider->releaseAppearanceTemplate(at);
    if (asynchronousLoaderEnabled)
        s_provider->enableAsynchronousLoader();
    return appearance;
}

void *ResourceIconManager::getObjectForClass(const std::string &name)
{
    if (providerMissing("ResourceIconManager::getObjectForClass"))
        return 0;

    ResourceIconMap::iterator it = s_icons.find(name);
    if (it != s_icons.end())
    {
        void *const cached = liveObject(it->second);
        if (cached)
            return cached;
    }

    // creates the s_icons entry for `name` when it does not exist yet
    std::string resourceClassFound;
    const void *const at = fetchAppearanceTemplateForClass(name, resourceClassFound);

    void *object = 0;
    if (at)
    {
        if (name != resourceClassFound)
            object = getObjectForClass(resourceClassFound);

        if (!object)
        {
            const bool asynchronousLoaderEnabled = s_provider->isAsynchronousLoaderEnabled();
            s_provider->disableAsynchronousLoader();
            object = s_provider->createObjectWithAppearance(s_provider->createAppearance(at));
            if (asynchronousLoaderEnabled)
                s_provider->enableAsynchronousLoader();
        }
        s_provider->releaseAppearanceTemplate(at);
    }

    if (it == s_icons.end())
        it = s_icons.find(name);
    if (it != s_icons.end())
        it->second.object = object;      // the original swaps the watcher; the old object (if any) is not deleted here

    return object;
}

void *ResourceIconManager::getObjectForType(const NetworkId &id)
{
    std::string parent;
    if (s_findTypeParent && s_findTypeParent(id, parent))
        return getObjectForClass(parent);
    Warning("ResourceIconManager::createObjectForType for invalid type [%s]", id.getValueString().c_str());
    return 0;
}

const void *ResourceIconManager::fetchTextureForClass(const std::string &name)
{
    void *const appearance = createAppearanceForClass(name);
    const void *texture = 0;
    if (appearance)
    {
        switch (s_provider->getMainTexture(appearance, texture))
        {
        case IconAssetProvider::TS_notSprite:
            Warning("ResourceIconManager::fetchTextureForClass [%s] is not a sprite", s_provider->getAppearanceTemplateNameOf(appearance).c_str());
            break;
        case IconAssetProvider::TS_noShader:
            Warning("ResourceIconManager::fetchTextureForClass [%s] has no shader", s_provider->getAppearanceTemplateNameOf(appearance).c_str());
            break;
        case IconAssetProvider::TS_noMainTexture:
            Warning("ResourceIconManager::fetchTextureForClass [%s] shader has no MAIN texture", s_provider->getAppearanceTemplateNameOf(appearance).c_str());
            break;
        case IconAssetProvider::TS_ok:
        case IconAssetProvider::TS_notStaticShader:
            break;
        }
        s_provider->destroyAppearance(appearance);
    }
    return texture;
}

const void *ResourceIconManager::fetchTextureForType(const NetworkId &id)
{
    std::string parent;
    if (s_findTypeParent && s_findTypeParent(id, parent))
        return fetchTextureForClass(parent);
    Warning("ResourceIconManager::fetchTextureForType for invalid type [%s]", id.getValueString().c_str());
    return 0;
}

size_t ResourceIconManager::getCachedIconCount()
{
    return s_icons.size();
}

bool ResourceIconManager::getCachedIcon(const std::string &name, std::string &templateName, std::string &resourceClass)
{
    const ResourceIconMap::const_iterator it = s_icons.find(name);
    if (it == s_icons.end())
        return false;
    templateName = it->second.appearanceTemplateName;
    resourceClass = it->second.resourceClass;
    return true;
}
