// ClientStaticObjectTemplate.h -- generated code (createObject only).
//
#ifndef SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTSTATICOBJECTTEMPLATE_H
#define SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTSTATICOBJECTTEMPLATE_H

#include "SharedStaticObjectTemplate.h"

class ClientStaticObjectTemplate : public SharedStaticObjectTemplate
{
public:
    explicit ClientStaticObjectTemplate(const std::string &filename);
    virtual ~ClientStaticObjectTemplate();
    static void install(bool allowDefaultTemplateParams = false);
    virtual Object *createObject() const;
    static ObjectTemplate *create(const std::string &filename);
    static bool getAllowDefaultTemplateParams();          // the flag install() stored (the original keeps it in a global that the Shared template accessors read)
    static const unsigned originalTemplateSize = 0x360;

private:
    ClientStaticObjectTemplate(const ClientStaticObjectTemplate &);
    ClientStaticObjectTemplate &operator=(const ClientStaticObjectTemplate &);
};

#endif
