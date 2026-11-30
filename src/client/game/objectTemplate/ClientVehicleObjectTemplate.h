// ClientVehicleObjectTemplate.h -- generated code (createObject only).
//
#ifndef SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTVEHICLEOBJECTTEMPLATE_H
#define SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTVEHICLEOBJECTTEMPLATE_H

#include "SharedVehicleObjectTemplate.h"

class ClientVehicleObjectTemplate : public SharedVehicleObjectTemplate
{
public:
    explicit ClientVehicleObjectTemplate(const std::string &filename);
    virtual ~ClientVehicleObjectTemplate();
    static void install(bool allowDefaultTemplateParams = false);
    virtual Object *createObject() const;
    static ObjectTemplate *create(const std::string &filename);
    static bool getAllowDefaultTemplateParams();          // the flag install() stored (the original keeps it in a global that the Shared template accessors read)
    static const unsigned originalTemplateSize = 0x518;

private:
    ClientVehicleObjectTemplate(const ClientVehicleObjectTemplate &);
    ClientVehicleObjectTemplate &operator=(const ClientVehicleObjectTemplate &);
};

#endif
