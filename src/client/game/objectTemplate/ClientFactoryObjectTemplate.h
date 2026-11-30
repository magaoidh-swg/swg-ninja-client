// ClientFactoryObjectTemplate.h -- generated code (createObject only).
//
#ifndef SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTFACTORYOBJECTTEMPLATE_H
#define SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTFACTORYOBJECTTEMPLATE_H

#include "SharedFactoryObjectTemplate.h"

class ClientFactoryObjectTemplate : public SharedFactoryObjectTemplate
{
public:
    explicit ClientFactoryObjectTemplate(const std::string &filename);
    virtual ~ClientFactoryObjectTemplate();
    static void install(bool allowDefaultTemplateParams = false);
    virtual Object *createObject() const;
    static ObjectTemplate *create(const std::string &filename);
    static bool getAllowDefaultTemplateParams();          // the flag install() stored (the original keeps it in a global that the Shared template accessors read)
    static const unsigned originalTemplateSize = 0x410;

private:
    ClientFactoryObjectTemplate(const ClientFactoryObjectTemplate &);
    ClientFactoryObjectTemplate &operator=(const ClientFactoryObjectTemplate &);
};

#endif
