// ClientVehicleObjectTemplate.cpp -- generated code (createObject only).
#include "ClientVehicleObjectTemplate.h"

#include "ClientObjectFactory.h"

namespace
{
    bool s_allowDefaultTemplateParams = false;
}

ClientVehicleObjectTemplate::ClientVehicleObjectTemplate(const std::string &filename) : SharedVehicleObjectTemplate(filename)
{
}

ClientVehicleObjectTemplate::~ClientVehicleObjectTemplate()
{
}

bool ClientVehicleObjectTemplate::getAllowDefaultTemplateParams()
{
    return s_allowDefaultTemplateParams;
}

ObjectTemplate *ClientVehicleObjectTemplate::create(const std::string &filename)
{
    return new ClientVehicleObjectTemplate(filename);
}

void ClientVehicleObjectTemplate::install(bool allowDefaultTemplateParams)
{
    s_allowDefaultTemplateParams = allowDefaultTemplateParams;
    SharedVehicleObjectTemplate::install();
    ObjectTemplateList::assignBinding(SharedVehicleObjectTemplate::tag, create);
}

Object *ClientVehicleObjectTemplate::createObject() const
{
    return ClientObjectFactory::create(ClientObjectFactory::K_Vehicle, this);   // the object class belongs to another library: operator new(0x3c8) + ctor
}
