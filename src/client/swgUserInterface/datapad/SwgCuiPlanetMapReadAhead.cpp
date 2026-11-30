// SwgCuiPlanetMapReadAhead.cpp -- see SwgCuiPlanetMapReadAhead.h.
#include "SwgCuiPlanetMapReadAhead.h"

#include "CuiLayer.h"
#include "DatapadExternals.h"
#include "Emitter.h"
#include "Log.h"
#include "Message.h"
#include "Receiver.h"
#include "SwgCuiPlanetMap.h"
#include "UIBaseObject.h"
#include "UIImage.h"
#include "UIImageStyle.h"
#include "UILowerString.h"
#include "UIManager.h"
#include "UIPage.h"

#include <algorithm>

namespace
{
    const char *const cs_loadingDisabled = "CuiLoadingManager::FullscreenLoadingDisabled";   // the loading screen went down (SwgCuiManager's listener)
    const char *const cs_sceneChanged = "Game::SCENE_CHANGED";

    std::vector<std::string> s_markedFiles;   // the canvases are found again through the UI manager's list when they are unmarked: no pointer is kept

    void addCanvas(const UICanvas *canvas, std::vector<const CuiLayer::TextureCanvas *> &canvases)
    {
        const CuiLayer::TextureCanvas *const texture = dynamic_cast<const CuiLayer::TextureCanvas *>(canvas);
        if (texture && !texture->GetTextureName().empty() && std::find(canvases.begin(), canvases.end(), texture) == canvases.end())
            canvases.push_back(texture);
    }

    void collectCanvases(const UIBaseObject &object, std::vector<const CuiLayer::TextureCanvas *> &canvases)
    {
        if (object.IsA(TUIImage))
        {
            const UIImage &image = static_cast<const UIImage &>(object);
            addCanvas(image.GetCanvas(), canvases);
            if (const UIImageStyle *const style = image.GetImageStyle())
                addCanvas(style->GetSourceCanvas(), canvases);
        }
        UIBaseObject::UIObjectList children;
        object.GetChildren(children);
        for (UIBaseObject::UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
            if (*i)
                collectCanvases(**i, canvases);
    }

    // the page of the current planet's map in the planet map's template page (the one SwgCuiPlanetMap::loadPlanetPage shows: the child of
    // "pageMaps" named after the scene).  A scene without a map of its own (space, an instance) shows the "default" page: nothing is read ahead for it (its
    // texture would be held for a window rarely opened there)
    const UIBaseObject *findPlanetPage(const std::string &sceneId)
    {
        UIPage *const root = UIManager::gUIManager().GetRootPage();
        if (!root)
            return nullptr;
        const UIBaseObject *const page = root->GetObjectFromPath(SwgCuiPlanetMap::PagePath, TUIPage);
        if (!page)
            return nullptr;
        const UIBaseObject *const codeData = page->GetObjectFromPath("CodeData", TUIData);
        UINarrowString mapsPath;
        if (!codeData || !codeData->GetPropertyNarrow(UILowerString("pageMaps"), mapsPath))
            return nullptr;
        const UIBaseObject *const maps = page->GetObjectFromPath(mapsPath.c_str());
        if (!maps)
            return nullptr;
        return sceneId.empty() ? nullptr : maps->GetChild(sceneId.c_str());
    }

    class Listener : public MessageDispatch::Receiver
    {
    public:
        Listener()
        {
            connectToMessage(cs_loadingDisabled);
            connectToMessage(cs_sceneChanged);
        }
        virtual void receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
        {
            if (message.isType(cs_sceneChanged))
                SwgCuiPlanetMapReadAhead::unmarkAll();
            else if (message.isType(cs_loadingDisabled) && CuiLayer::TextureCanvas::IsReadAheadOn())
            {
                const std::string sceneId = DatapadExternals::hooks().getSceneId ? DatapadExternals::hooks().getSceneId() : std::string();
                const int marked = SwgCuiPlanetMapReadAhead::markPlanet(sceneId);
                std::string files;
                for (size_t i = 0; i < SwgCuiPlanetMapReadAhead::getMarkedFiles().size(); ++i)
                    files += (i ? ", " : "") + SwgCuiPlanetMapReadAhead::getMarkedFiles()[i];
                Log::write("ClientImprovements: smoothPlay: the planet map of '%s' is read ahead for its first draw: %d canvas%s (%s)", sceneId.c_str(), marked,
                           marked == 1 ? "" : "es", files.c_str());
            }
        }
    };

    Listener *s_listener = nullptr;
}

void SwgCuiPlanetMapReadAhead::install()
{
    if (!s_listener)
        s_listener = new Listener;
}

void SwgCuiPlanetMapReadAhead::remove()
{
    unmarkAll();
    delete s_listener;
    s_listener = nullptr;
}

void SwgCuiPlanetMapReadAhead::collectTextureFiles(const UIBaseObject &root, std::vector<std::string> &files)
{
    std::vector<const CuiLayer::TextureCanvas *> canvases;
    collectCanvases(root, canvases);
    for (size_t i = 0; i < canvases.size(); ++i)
        if (std::find(files.begin(), files.end(), canvases[i]->GetTextureName()) == files.end())
            files.push_back(canvases[i]->GetTextureName());
}

int SwgCuiPlanetMapReadAhead::markPlanet(const std::string &sceneId)
{
    unmarkAll();
    if (!CuiLayer::TextureCanvas::IsReadAheadOn())
        return 0;
    const UIBaseObject *const planet = findPlanetPage(sceneId);
    if (!planet)
        return 0;
    std::vector<const CuiLayer::TextureCanvas *> canvases;
    collectCanvases(*planet, canvases);
    for (size_t i = 0; i < canvases.size(); ++i)
    {
        // the canvases are the UI manager's (shared by the template page and the window's duplicate of it); marking one changes nothing it draws
        CuiLayer::TextureCanvas *const canvas = const_cast<CuiLayer::TextureCanvas *>(canvases[i]);
        canvas->SetReadAhead(true);
        s_markedFiles.push_back(canvas->GetTextureName());
    }
    return static_cast<int>(canvases.size());
}

void SwgCuiPlanetMapReadAhead::unmarkAll()
{
    if (s_markedFiles.empty())
        return;
    // every marked canvas the UI manager still has (a destroyed one dropped its held bytes itself, ~TextureCanvas)
    std::vector<UICanvas *> canvases;
    UIManager::gUIManager().GetCanvases(canvases);
    for (size_t i = 0; i < canvases.size(); ++i)
        if (CuiLayer::TextureCanvas *const texture = dynamic_cast<CuiLayer::TextureCanvas *>(canvases[i]))
            if (texture->GetReadAhead())
                texture->SetReadAhead(false);         // the held bytes of its file go
    s_markedFiles.clear();
}

const std::vector<std::string> &SwgCuiPlanetMapReadAhead::getMarkedFiles() { return s_markedFiles; }
