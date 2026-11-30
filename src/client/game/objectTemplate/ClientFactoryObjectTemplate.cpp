// ClientFactoryObjectTemplate.cpp -- generated code (createObject only).
#include "ClientFactoryObjectTemplate.h"

#include "ClientObjectFactory.h"

namespace
{
    bool s_allowDefaultTemplateParams = false;
}

ClientFactoryObjectTemplate::ClientFactoryObjectTemplate(const std::string &filename) : SharedFactoryObjectTemplate(filename)
{
}

ClientFactoryObjectTemplate::~ClientFactoryObjectTemplate()
{
}

bool ClientFactoryObjectTemplate::getAllowDefaultTemplateParams()
{
    return s_allowDefaultTemplateParams;
}

ObjectTemplate *ClientFactoryObjectTemplate::create(const std::string &filename)
{
    return new ClientFactoryObjectTemplate(filename);
}

void ClientFactoryObjectTemplate::install(bool allowDefaultTemplateParams)
{
    s_allowDefaultTemplateParams = allowDefaultTemplateParams;
    SharedFactoryObjectTemplate::install();
    ObjectTemplateList::assignBinding(SharedFactoryObjectTemplate::tag, create);
}

Object *ClientFactoryObjectTemplate::createObject() const
{
    return ClientObjectFactory::create(ClientObjectFactory::K_Factory, this);   // object class of another library: operator new(0x3c8) + ctor
}
