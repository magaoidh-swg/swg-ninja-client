// ClientObjectTemplate.h -- generated code (createObject only).
//
#ifndef SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTOBJECTTEMPLATE_H
#define SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTOBJECTTEMPLATE_H

#include "SharedObjectTemplate.h"

class ClientObjectTemplate : public SharedObjectTemplate
{
public:
    explicit ClientObjectTemplate(const std::string &filename);
    virtual ~ClientObjectTemplate();
    static void install(bool allowDefaultTemplateParams = false);
    virtual Object *createObject() const;
    static ObjectTemplate *create(const std::string &filename);
    static bool getAllowDefaultTemplateParams();          // the flag install() stored (the original keeps it in a global that the Shared template accessors read)
    static const unsigned originalTemplateSize = 0x358;

private:
    ClientObjectTemplate(const ClientObjectTemplate &);
    ClientObjectTemplate &operator=(const ClientObjectTemplate &);
};

#endif
