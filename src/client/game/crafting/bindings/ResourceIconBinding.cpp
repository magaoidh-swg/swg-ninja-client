// ResourceIconBinding.cpp -- see ResourceIconBinding.h.
#include "ResourceIconBinding.h"

#include "Appearance.h"
#include "AppearanceTemplate.h"
#include "AppearanceTemplateList.h"
#include "ClientObjectServices.h"
#include "ExitChain.h"
#include "Object.h"
#include "SpriteAppearance.h"
#include "StaticShader.h"
#include "Watcher.h"
#include "clientGraphics/Texture.h"

#include <map>
#include <string>

namespace
{
    const Tag s_tagMain = 0x4d41494e;       // 'MAIN', the tag of StaticShader::getTexture

    class EngineIconAssetProvider : public IconAssetProvider
    {
    public:
        virtual ~EngineIconAssetProvider()
        {
            for (std::map<Object *, Watcher<Object> *>::iterator it = m_objects.begin(); it != m_objects.end(); ++it)
                delete it->second;
            m_objects.clear();
        }

        virtual bool treeFileExists(const std::string &fileName) { return AppearanceTemplateList::fileExists(fileName.c_str()); }          // TreeFile::exists through the installed file provider

        virtual const void *fetchAppearanceTemplate(const std::string &fileName) { return AppearanceTemplateList::fetch(fileName.c_str()); }

        virtual std::string getAppearanceTemplateName(const void *appearanceTemplate)
        {
            const char *const name = static_cast<const AppearanceTemplate *>(appearanceTemplate)->getName();
            return name ? std::string(name) : std::string();
        }

        virtual void releaseAppearanceTemplate(const void *appearanceTemplate) { AppearanceTemplateList::release(static_cast<const AppearanceTemplate *>(appearanceTemplate)); }

        // the same seam DetailAppearanceTemplate::fetchDetail uses (ClientObjectHost): the application that runs the asynchronous loader binds it
        virtual bool isAsynchronousLoaderEnabled() { return ClientObjectHost::get().asynchronousLoaderIsEnabled(); }
        virtual void disableAsynchronousLoader() { ClientObjectHost::get().asynchronousLoaderDisable(); }
        virtual void enableAsynchronousLoader() { ClientObjectHost::get().asynchronousLoaderEnable(); }

        virtual void *createAppearance(const void *appearanceTemplate) { return static_cast<const AppearanceTemplate *>(appearanceTemplate)->createAppearance(); }   // vtable +4

        virtual void destroyAppearance(void *appearance) { delete static_cast<Appearance *>(appearance); }                                           // slot 0

        // a new Object (0xa0 bytes), then Object::setAppearance; the entry's Watcher<Object> (+0x34 of the map node, here the watcher kept per object).
        // A watcher stays in the map after its object is gone (cleared by the object's destructor), so the question "is it alive" keeps its answer; a later object at the
        // same address replaces it.
        virtual void *createObjectWithAppearance(void *appearance)
        {
            Object *const object = new Object();
            object->setAppearance(static_cast<Appearance *>(appearance));
            Watcher<Object> *&slot = m_objects[object];
            delete slot;
            slot = new Watcher<Object>(object);
            return object;
        }

        virtual void destroyObject(void *object)
        {
            Object *const o = static_cast<Object *>(object);
            const std::map<Object *, Watcher<Object> *>::const_iterator it = m_objects.find(o);
            if (it != m_objects.end() && it->second->getPointer() == nullptr)
                return;                                                                 // already deleted elsewhere: the watcher was cleared
            delete o;                                                                   // slot 0; the watcher in the map reads null from now on
        }

        // false once the watcher was cleared (the object was deleted); an object this provider did not create has no watcher and counts as alive
        virtual bool isObjectAlive(void *object)
        {
            const std::map<Object *, Watcher<Object> *>::const_iterator it = m_objects.find(static_cast<Object *>(object));
            return it == m_objects.end() ? object != nullptr : it->second->getPointer() != nullptr;
        }

        virtual TextureStatus getMainTexture(void *appearance, const void *&texture)
        {
            const SpriteAppearance *const sprite = dynamic_cast<const SpriteAppearance *>(static_cast<Appearance *>(appearance));
            if (!sprite)
                return TS_notSprite;
            const Shader *const shader = sprite->getShader();
            if (!shader)
                return TS_noShader;
            const StaticShader *const staticShader = dynamic_cast<const StaticShader *>(shader);
            if (!staticShader)
                return TS_notStaticShader;
            const Texture *mainTexture = nullptr;
            if (!staticShader->getTexture(s_tagMain, mainTexture))
                return TS_noMainTexture;
            if (mainTexture)
                mainTexture->fetch();                                                                                                       // the original has no null test; a placeholder texture slot is the only way to get one
            texture = mainTexture;
            return TS_ok;
        }

        virtual std::string getAppearanceTemplateNameOf(void *appearance)
        {
            const AppearanceTemplate *const t = static_cast<Appearance *>(appearance)->getAppearanceTemplate();
            const char *const name = t ? t->getName() : nullptr;
            return name ? std::string(name) : std::string();
        }

    private:
        std::map<Object *, Watcher<Object> *> m_objects;
    };

    bool s_installed = false;
}

IconAssetProvider &ResourceIconBinding::provider()
{
    static EngineIconAssetProvider s_provider;
    return s_provider;
}

bool ResourceIconBinding::isInstalled() { return s_installed; }

void ResourceIconBinding::install()
{
    if (s_installed)
        return;
    s_installed = true;
    ResourceIconManager::setAssetProvider(&provider());
    ResourceIconManager::install();
    ExitChain::add(&ResourceIconBinding::remove, "ResourceIconManager::remove", 0, false);       // the ClientGame shutdown entry
}

void ResourceIconBinding::remove()
{
    if (!s_installed)
        return;
    ResourceIconManager::remove();
    ResourceIconManager::setAssetProvider(nullptr);
    s_installed = false;
}
