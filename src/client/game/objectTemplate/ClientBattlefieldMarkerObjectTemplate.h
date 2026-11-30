// ClientBattlefieldMarkerObjectTemplate.h -- generated code (createObject only).
//
#ifndef SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTBATTLEFIELDMARKEROBJECTTEMPLATE_H
#define SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTBATTLEFIELDMARKEROBJECTTEMPLATE_H

#include "SharedBattlefieldMarkerObjectTemplate.h"

class ClientBattlefieldMarkerObjectTemplate : public SharedBattlefieldMarkerObjectTemplate
{
public:
    explicit ClientBattlefieldMarkerObjectTemplate(const std::string &filename);
    virtual ~ClientBattlefieldMarkerObjectTemplate();
    static void install(bool allowDefaultTemplateParams = false);
    virtual Object *createObject() const;
    static ObjectTemplate *create(const std::string &filename);
    static bool getAllowDefaultTemplateParams();          // the flag install() stored (the original keeps it in a global that the Shared template accessors read)
    static const unsigned originalTemplateSize = 0x440;

private:
    ClientBattlefieldMarkerObjectTemplate(const ClientBattlefieldMarkerObjectTemplate &);
    ClientBattlefieldMarkerObjectTemplate &operator=(const ClientBattlefieldMarkerObjectTemplate &);
};

#endif
