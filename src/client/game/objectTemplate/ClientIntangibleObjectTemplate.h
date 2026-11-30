// ClientIntangibleObjectTemplate.h -- generated code (createObject only).
//
#ifndef SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTINTANGIBLEOBJECTTEMPLATE_H
#define SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTINTANGIBLEOBJECTTEMPLATE_H

#include "SharedIntangibleObjectTemplate.h"

class ClientIntangibleObjectTemplate : public SharedIntangibleObjectTemplate
{
public:
    explicit ClientIntangibleObjectTemplate(const std::string &filename);
    virtual ~ClientIntangibleObjectTemplate();
    static void install(bool allowDefaultTemplateParams = false);
    virtual Object *createObject() const;
    static ObjectTemplate *create(const std::string &filename);
    static bool getAllowDefaultTemplateParams();          // the flag install() stored (the original keeps it in a global that the Shared template accessors read)
    static const unsigned originalTemplateSize = 0x360;

private:
    ClientIntangibleObjectTemplate(const ClientIntangibleObjectTemplate &);
    ClientIntangibleObjectTemplate &operator=(const ClientIntangibleObjectTemplate &);
};

#endif
