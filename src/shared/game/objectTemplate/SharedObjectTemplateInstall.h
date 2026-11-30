// SharedObjectTemplateInstall.h -- GENERATED. Registers every Shared*ObjectTemplate (and nested struct) with the
// ObjectTemplateList, in the order of the original registerMe calls (addresses in SharedObjectTemplateInstall.cpp).
#ifndef SWG_SHARED_GAME_OBJECTTEMPLATE_INSTALL_H
#define SWG_SHARED_GAME_OBJECTTEMPLATE_INSTALL_H

#include <string>
#include <vector>

namespace SharedObjectTemplates
{
    void installAll();                        // registerTemplate for all 30 tags
    struct Registration { const char *className; const char *tag; unsigned registerMeAddress; unsigned originalSize; };
    const std::vector<Registration> &registrations();
}

#endif
