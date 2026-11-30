// ClientUniverseObjectTemplate.h -- generated code (createObject only).
//
#ifndef SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTUNIVERSEOBJECTTEMPLATE_H
#define SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTUNIVERSEOBJECTTEMPLATE_H

#include "SharedUniverseObjectTemplate.h"

class ClientUniverseObjectTemplate : public SharedUniverseObjectTemplate
{
public:
    explicit ClientUniverseObjectTemplate(const std::string &filename);
    virtual ~ClientUniverseObjectTemplate();
    static void install(bool allowDefaultTemplateParams = false);
    virtual Object *createObject() const;
    static ObjectTemplate *create(const std::string &filename);
    static bool getAllowDefaultTemplateParams();          // the flag install() stored (the original keeps it in a global that the Shared template accessors read)
    static const unsigned originalTemplateSize = 0x360;

private:
    ClientUniverseObjectTemplate(const ClientUniverseObjectTemplate &);
    ClientUniverseObjectTemplate &operator=(const ClientUniverseObjectTemplate &);
};

#endif
