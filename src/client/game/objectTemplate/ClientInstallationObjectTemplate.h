// ClientInstallationObjectTemplate.h -- generated code (createObject only).
//
#ifndef SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTINSTALLATIONOBJECTTEMPLATE_H
#define SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTINSTALLATIONOBJECTTEMPLATE_H

#include "SharedInstallationObjectTemplate.h"

class ClientInstallationObjectTemplate : public SharedInstallationObjectTemplate
{
public:
    explicit ClientInstallationObjectTemplate(const std::string &filename);
    virtual ~ClientInstallationObjectTemplate();
    static void install(bool allowDefaultTemplateParams = false);
    virtual Object *createObject() const;
    static ObjectTemplate *create(const std::string &filename);
    static bool getAllowDefaultTemplateParams();          // the flag install() stored (the original keeps it in a global that the Shared template accessors read)
    static const unsigned originalTemplateSize = 0x410;

private:
    ClientInstallationObjectTemplate(const ClientInstallationObjectTemplate &);
    ClientInstallationObjectTemplate &operator=(const ClientInstallationObjectTemplate &);
};

#endif
