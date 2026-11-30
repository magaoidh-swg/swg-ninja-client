// ClientMissionObjectTemplate.h -- generated code (createObject only).
//
#ifndef SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTMISSIONOBJECTTEMPLATE_H
#define SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTMISSIONOBJECTTEMPLATE_H

#include "SharedMissionObjectTemplate.h"

class ClientMissionObjectTemplate : public SharedMissionObjectTemplate
{
public:
    explicit ClientMissionObjectTemplate(const std::string &filename);
    virtual ~ClientMissionObjectTemplate();
    static void install(bool allowDefaultTemplateParams = false);
    virtual Object *createObject() const;
    static ObjectTemplate *create(const std::string &filename);
    static bool getAllowDefaultTemplateParams();          // the flag install() stored (the original keeps it in a global that the Shared template accessors read)
    static const unsigned originalTemplateSize = 0x368;

private:
    ClientMissionObjectTemplate(const ClientMissionObjectTemplate &);
    ClientMissionObjectTemplate &operator=(const ClientMissionObjectTemplate &);
};

#endif
