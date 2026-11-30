// ClientCreatureObjectTemplate.h -- generated code (createObject only).
//
#ifndef SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTCREATUREOBJECTTEMPLATE_H
#define SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTCREATUREOBJECTTEMPLATE_H

#include "SharedCreatureObjectTemplate.h"

class ClientCreatureObjectTemplate : public SharedCreatureObjectTemplate
{
public:
    explicit ClientCreatureObjectTemplate(const std::string &filename);
    virtual ~ClientCreatureObjectTemplate();
    static void install(bool allowDefaultTemplateParams = false);
    virtual Object *createObject() const;
    static ObjectTemplate *create(const std::string &filename);
    static bool getAllowDefaultTemplateParams();          // the flag install() stored (the original keeps it in a global that the Shared template accessors read)
    static const unsigned originalTemplateSize = 0x788;

private:
    ClientCreatureObjectTemplate(const ClientCreatureObjectTemplate &);
    ClientCreatureObjectTemplate &operator=(const ClientCreatureObjectTemplate &);
};

#endif
