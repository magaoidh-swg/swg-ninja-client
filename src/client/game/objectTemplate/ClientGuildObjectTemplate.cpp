// ClientGuildObjectTemplate.cpp -- generated code (createObject only).
#include "ClientGuildObjectTemplate.h"

#include "ClientObjectFactory.h"

namespace
{
    bool s_allowDefaultTemplateParams = false;
}

ClientGuildObjectTemplate::ClientGuildObjectTemplate(const std::string &filename) : SharedGuildObjectTemplate(filename)
{
}

ClientGuildObjectTemplate::~ClientGuildObjectTemplate()
{
}

bool ClientGuildObjectTemplate::getAllowDefaultTemplateParams()
{
    return s_allowDefaultTemplateParams;
}

ObjectTemplate *ClientGuildObjectTemplate::create(const std::string &filename)
{
    return new ClientGuildObjectTemplate(filename);
}

void ClientGuildObjectTemplate::install(bool allowDefaultTemplateParams)
{
    s_allowDefaultTemplateParams = allowDefaultTemplateParams;
    SharedGuildObjectTemplate::install();
    ObjectTemplateList::assignBinding(SharedGuildObjectTemplate::tag, create);
}

Object *ClientGuildObjectTemplate::createObject() const
{
    return ClientObjectFactory::create(ClientObjectFactory::K_Guild, this);   // object class of another library: operator new(0x2c0) + ctor
}
