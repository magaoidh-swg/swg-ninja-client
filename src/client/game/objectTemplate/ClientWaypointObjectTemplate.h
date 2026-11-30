// ClientWaypointObjectTemplate.h -- generated code (createObject only).
//
#ifndef SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTWAYPOINTOBJECTTEMPLATE_H
#define SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTWAYPOINTOBJECTTEMPLATE_H

#include "SharedWaypointObjectTemplate.h"

class ClientWaypointObjectTemplate : public SharedWaypointObjectTemplate
{
public:
    explicit ClientWaypointObjectTemplate(const std::string &filename);
    virtual ~ClientWaypointObjectTemplate();
    static void install(bool allowDefaultTemplateParams = false);
    virtual Object *createObject() const;
    static ObjectTemplate *create(const std::string &filename);
    static bool getAllowDefaultTemplateParams();          // the flag install() stored (the original keeps it in a global that the Shared template accessors read)
    static const unsigned originalTemplateSize = 0x368;

private:
    ClientWaypointObjectTemplate(const ClientWaypointObjectTemplate &);
    ClientWaypointObjectTemplate &operator=(const ClientWaypointObjectTemplate &);
};

#endif
