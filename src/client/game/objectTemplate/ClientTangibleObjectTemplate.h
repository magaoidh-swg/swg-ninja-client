// ClientTangibleObjectTemplate.h -- generated code (createObject only).
//
#ifndef SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTTANGIBLEOBJECTTEMPLATE_H
#define SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTTANGIBLEOBJECTTEMPLATE_H

#include "SharedTangibleObjectTemplate.h"

class ClientTangibleObjectTemplate : public SharedTangibleObjectTemplate
{
public:
    explicit ClientTangibleObjectTemplate(const std::string &filename);
    virtual ~ClientTangibleObjectTemplate();
    static void install(bool allowDefaultTemplateParams = false);
    virtual Object *createObject() const;
    static ObjectTemplate *create(const std::string &filename);
    static bool getAllowDefaultTemplateParams();          // the flag install() stored (the original keeps it in a global that the Shared template accessors read)
    static const unsigned originalTemplateSize = 0x408;

private:
    ClientTangibleObjectTemplate(const ClientTangibleObjectTemplate &);
    ClientTangibleObjectTemplate &operator=(const ClientTangibleObjectTemplate &);
};

#endif
