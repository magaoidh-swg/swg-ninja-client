// UILoaderSetup.h -- registers the object factories with a UILoader.
#ifndef SWG_CLIENT_UI_UILOADERSETUP_H
#define SWG_CLIENT_UI_UILOADERSETUP_H

#include "UILoaderExtension.h"

#include <utility>
#include <vector>

class UILoader;

namespace UILoaderSetup
{
    void performSetup(UILoader &loader);   // the classes of this library, then the registered extensions

    // Other libraries add their factories here (static registration); every UILoader created afterwards receives them in registration order.
    void registerExtension(const char *tagName, const UILoaderExtension *extension);
    const std::vector<std::pair<const char *, const UILoaderExtension *> > &registeredExtensions();
}

#endif
