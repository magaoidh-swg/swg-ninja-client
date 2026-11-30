// ClientGroupObjectTemplate.h -- generated code (createObject only).
//
#ifndef SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTGROUPOBJECTTEMPLATE_H
#define SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTGROUPOBJECTTEMPLATE_H

#include "SharedGroupObjectTemplate.h"

class ClientGroupObjectTemplate : public SharedGroupObjectTemplate
{
public:
    explicit ClientGroupObjectTemplate(const std::string &filename);
    virtual ~ClientGroupObjectTemplate();
    static void install(bool allowDefaultTemplateParams = false);
    virtual Object *createObject() const;
    static ObjectTemplate *create(const std::string &filename);
    static bool getAllowDefaultTemplateParams();          // the flag install() stored (the original keeps it in a global that the Shared template accessors read)
    static const unsigned originalTemplateSize = 0x368;

private:
    ClientGroupObjectTemplate(const ClientGroupObjectTemplate &);
    ClientGroupObjectTemplate &operator=(const ClientGroupObjectTemplate &);
};

#endif
