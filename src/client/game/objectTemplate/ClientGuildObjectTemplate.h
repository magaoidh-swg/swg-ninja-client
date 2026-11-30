// ClientGuildObjectTemplate.h -- generated code (createObject only).
//
#ifndef SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTGUILDOBJECTTEMPLATE_H
#define SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTGUILDOBJECTTEMPLATE_H

#include "SharedGuildObjectTemplate.h"

class ClientGuildObjectTemplate : public SharedGuildObjectTemplate
{
public:
    explicit ClientGuildObjectTemplate(const std::string &filename);
    virtual ~ClientGuildObjectTemplate();
    static void install(bool allowDefaultTemplateParams = false);
    virtual Object *createObject() const;
    static ObjectTemplate *create(const std::string &filename);
    static bool getAllowDefaultTemplateParams();          // the flag install() stored (the original keeps it in a global that the Shared template accessors read)
    static const unsigned originalTemplateSize = 0x368;

private:
    ClientGuildObjectTemplate(const ClientGuildObjectTemplate &);
    ClientGuildObjectTemplate &operator=(const ClientGuildObjectTemplate &);
};

#endif
