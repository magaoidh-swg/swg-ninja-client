// CuiWidgets3dSetup.cpp -- see CuiWidgets3dSetup.h.
#include "CuiWidgets3dSetup.h"

#include "ClientObject.h"
#include "CuiGenericRenderer.h"
#include "CuiWidget3dObjectListViewer.h"
#include "CuiWidget3dObjectViewer.h"
#include "CuiWidget3dPaperdoll.h"
#include "UILoaderSetup.h"

#include <cstring>

namespace
{
    // the static UIStandardLoader<T> objects
    const UIStandardLoader<CuiWidget3dObjectViewer> s_objectViewerLoader;
    const UIStandardLoader<CuiWidget3dPaperdoll> s_paperdollLoader;
    const UIStandardLoader<CuiWidget3dObjectListViewer> s_objectListViewerLoader;
    const UIStandardLoader<CuiGenericRenderer> s_genericRendererLoader;

    void registerIfAbsent(const char *tag, const UILoaderExtension *loader)
    {
        if (!CuiWidgets3dSetup::isRegistered(tag))
            UILoaderSetup::registerExtension(tag, loader);
    }
}

bool CuiWidgets3dSetup::isRegistered(const char *tag)
{
    const std::vector<std::pair<const char *, const UILoaderExtension *> > &all = UILoaderSetup::registeredExtensions();
    for (size_t i = 0; i < all.size(); ++i)
        if (std::strcmp(all[i].first, tag) == 0)
            return true;
    return false;
}

const char *CuiWidgets3dSetup::getTagName(int index)
{
    static const char *const tags[TagCount] = { CuiWidget3dObjectViewer::TypeName, CuiWidget3dPaperdoll::TypeName, CuiWidget3dObjectListViewer::TypeName,
                                                CuiGenericRenderer::TypeName };
    return index >= 0 && index < TagCount ? tags[index] : nullptr;
}

// the four AddToken calls of that belong to this package, in their order (after the static install)
void CuiWidgets3dSetup::install()
{
    CuiWidget3dObjectListViewer::install();                  // CuiLayer::Loader::install (debug flags, remove on exit)
    registerIfAbsent(CuiWidget3dObjectViewer::TypeName, &s_objectViewerLoader);
    registerIfAbsent(CuiWidget3dPaperdoll::TypeName, &s_paperdollLoader);
    registerIfAbsent(CuiWidget3dObjectListViewer::TypeName, &s_objectListViewerLoader);
    registerIfAbsent(CuiGenericRenderer::TypeName, &s_genericRendererLoader);
}
