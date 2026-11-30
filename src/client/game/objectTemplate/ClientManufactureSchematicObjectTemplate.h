// ClientManufactureSchematicObjectTemplate.h -- generated code (createObject only).
//
#ifndef SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTMANUFACTURESCHEMATICOBJECTTEMPLATE_H
#define SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTMANUFACTURESCHEMATICOBJECTTEMPLATE_H

#include "SharedManufactureSchematicObjectTemplate.h"

class ClientManufactureSchematicObjectTemplate : public SharedManufactureSchematicObjectTemplate
{
public:
    explicit ClientManufactureSchematicObjectTemplate(const std::string &filename);
    virtual ~ClientManufactureSchematicObjectTemplate();
    static void install(bool allowDefaultTemplateParams = false);
    virtual Object *createObject() const;
    static ObjectTemplate *create(const std::string &filename);
    static bool getAllowDefaultTemplateParams();          // the flag install() stored (the original keeps it in a global that the Shared template accessors read)
    static const unsigned originalTemplateSize = 0x368;

private:
    ClientManufactureSchematicObjectTemplate(const ClientManufactureSchematicObjectTemplate &);
    ClientManufactureSchematicObjectTemplate &operator=(const ClientManufactureSchematicObjectTemplate &);
};

#endif
