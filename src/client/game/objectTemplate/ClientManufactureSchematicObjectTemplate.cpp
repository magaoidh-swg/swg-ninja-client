// ClientManufactureSchematicObjectTemplate.cpp -- generated code (createObject only).
#include "ClientManufactureSchematicObjectTemplate.h"

#include "ClientObjectFactory.h"

namespace
{
    bool s_allowDefaultTemplateParams = false;
}

ClientManufactureSchematicObjectTemplate::ClientManufactureSchematicObjectTemplate(const std::string &filename) : SharedManufactureSchematicObjectTemplate(filename)
{
}

ClientManufactureSchematicObjectTemplate::~ClientManufactureSchematicObjectTemplate()
{
}

bool ClientManufactureSchematicObjectTemplate::getAllowDefaultTemplateParams()
{
    return s_allowDefaultTemplateParams;
}

ObjectTemplate *ClientManufactureSchematicObjectTemplate::create(const std::string &filename)
{
    return new ClientManufactureSchematicObjectTemplate(filename);
}

void ClientManufactureSchematicObjectTemplate::install(bool allowDefaultTemplateParams)
{
    s_allowDefaultTemplateParams = allowDefaultTemplateParams;
    SharedManufactureSchematicObjectTemplate::install();
    ObjectTemplateList::assignBinding(SharedManufactureSchematicObjectTemplate::tag, create);
}

Object *ClientManufactureSchematicObjectTemplate::createObject() const
{
    return ClientObjectFactory::create(ClientObjectFactory::K_ManufactureSchematic, this);   // object class of another library: operator new(0x3c0) + ctor
}
