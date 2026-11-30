// ClientGroupObjectTemplate.cpp -- generated code (createObject only).
#include "ClientGroupObjectTemplate.h"

#include "ClientObjectFactory.h"

namespace
{
    bool s_allowDefaultTemplateParams = false;
}

ClientGroupObjectTemplate::ClientGroupObjectTemplate(const std::string &filename) : SharedGroupObjectTemplate(filename)
{
}

ClientGroupObjectTemplate::~ClientGroupObjectTemplate()
{
}

bool ClientGroupObjectTemplate::getAllowDefaultTemplateParams()
{
    return s_allowDefaultTemplateParams;
}

ObjectTemplate *ClientGroupObjectTemplate::create(const std::string &filename)
{
    return new ClientGroupObjectTemplate(filename);
}

void ClientGroupObjectTemplate::install(bool allowDefaultTemplateParams)
{
    s_allowDefaultTemplateParams = allowDefaultTemplateParams;
    SharedGroupObjectTemplate::install();
    ObjectTemplateList::assignBinding(SharedGroupObjectTemplate::tag, create);
}

Object *ClientGroupObjectTemplate::createObject() const
{
    return ClientObjectFactory::create(ClientObjectFactory::K_Group, this);   // object class of another library: operator new(0x390) + ctor
}
