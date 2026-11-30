// ClientBattlefieldMarkerObjectTemplate.cpp -- generated code (createObject only).
#include "ClientBattlefieldMarkerObjectTemplate.h"

#include "ClientObjectFactory.h"

namespace
{
    bool s_allowDefaultTemplateParams = false;
}

ClientBattlefieldMarkerObjectTemplate::ClientBattlefieldMarkerObjectTemplate(const std::string &filename) : SharedBattlefieldMarkerObjectTemplate(filename)
{
}

ClientBattlefieldMarkerObjectTemplate::~ClientBattlefieldMarkerObjectTemplate()
{
}

bool ClientBattlefieldMarkerObjectTemplate::getAllowDefaultTemplateParams()
{
    return s_allowDefaultTemplateParams;
}

ObjectTemplate *ClientBattlefieldMarkerObjectTemplate::create(const std::string &filename)
{
    return new ClientBattlefieldMarkerObjectTemplate(filename);
}

void ClientBattlefieldMarkerObjectTemplate::install(bool allowDefaultTemplateParams)
{
    s_allowDefaultTemplateParams = allowDefaultTemplateParams;
    SharedBattlefieldMarkerObjectTemplate::install();
    ObjectTemplateList::assignBinding(SharedBattlefieldMarkerObjectTemplate::tag, create);
}

Object *ClientBattlefieldMarkerObjectTemplate::createObject() const
{
    return ClientObjectFactory::create(ClientObjectFactory::K_BattlefieldMarker, this);   // the object class belongs to another library: operator new(0x3c8) + ctor
}
