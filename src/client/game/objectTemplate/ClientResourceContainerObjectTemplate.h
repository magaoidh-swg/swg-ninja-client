// ClientResourceContainerObjectTemplate.h -- generated code (createObject only).
//
#ifndef SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTRESOURCECONTAINEROBJECTTEMPLATE_H
#define SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTRESOURCECONTAINEROBJECTTEMPLATE_H

#include "SharedResourceContainerObjectTemplate.h"

class ClientResourceContainerObjectTemplate : public SharedResourceContainerObjectTemplate
{
public:
    explicit ClientResourceContainerObjectTemplate(const std::string &filename);
    virtual ~ClientResourceContainerObjectTemplate();
    static void install(bool allowDefaultTemplateParams = false);
    virtual Object *createObject() const;
    static ObjectTemplate *create(const std::string &filename);
    static bool getAllowDefaultTemplateParams();          // the flag install() stored (the original keeps it in a global that the Shared template accessors read)
    static const unsigned originalTemplateSize = 0x410;

private:
    ClientResourceContainerObjectTemplate(const ClientResourceContainerObjectTemplate &);
    ClientResourceContainerObjectTemplate &operator=(const ClientResourceContainerObjectTemplate &);
};

#endif
