// ClientObjectTemplateInstall.h -- installs the Client*ObjectTemplate classes in the order and with the arguments of SetupClientGame::install.
//
#ifndef SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTOBJECTTEMPLATEINSTALL_H
#define SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTOBJECTTEMPLATEINSTALL_H

#include <string>
#include <vector>

namespace ClientObjectTemplates
{
    void installAll(bool viewer);

    struct Registration
    {
        const char *className;
        const char *tag;
        unsigned installAddress;
        unsigned createObjectAddress;
        unsigned objectConstructorAddress;   // 0 when createObject returns NULL
    };
    const std::vector<Registration> &registrations();   // in install order
}

#endif
