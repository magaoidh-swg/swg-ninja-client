// ClientPlayerObjectTemplate.h -- generated code (createObject only).
//
#ifndef SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTPLAYEROBJECTTEMPLATE_H
#define SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTPLAYEROBJECTTEMPLATE_H

#include "SharedPlayerObjectTemplate.h"

class ClientPlayerObjectTemplate : public SharedPlayerObjectTemplate
{
public:
    explicit ClientPlayerObjectTemplate(const std::string &filename);
    virtual ~ClientPlayerObjectTemplate();
    static void install(bool allowDefaultTemplateParams = false);
    virtual Object *createObject() const;
    static ObjectTemplate *create(const std::string &filename);
    static bool getAllowDefaultTemplateParams();          // the flag install() stored (the original keeps it in a global that the Shared template accessors read)
    static const unsigned originalTemplateSize = 0x368;

private:
    ClientPlayerObjectTemplate(const ClientPlayerObjectTemplate &);
    ClientPlayerObjectTemplate &operator=(const ClientPlayerObjectTemplate &);
};

#endif
