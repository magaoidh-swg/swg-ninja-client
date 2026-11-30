// ClientPlayerObjectTemplate.cpp -- generated code (createObject only).
#include "ClientPlayerObjectTemplate.h"

#include "ClientObjectFactory.h"

namespace
{
    bool s_allowDefaultTemplateParams = false;
}

ClientPlayerObjectTemplate::ClientPlayerObjectTemplate(const std::string &filename) : SharedPlayerObjectTemplate(filename)
{
}

ClientPlayerObjectTemplate::~ClientPlayerObjectTemplate()
{
}

bool ClientPlayerObjectTemplate::getAllowDefaultTemplateParams()
{
    return s_allowDefaultTemplateParams;
}

ObjectTemplate *ClientPlayerObjectTemplate::create(const std::string &filename)
{
    return new ClientPlayerObjectTemplate(filename);
}

void ClientPlayerObjectTemplate::install(bool allowDefaultTemplateParams)
{
    s_allowDefaultTemplateParams = allowDefaultTemplateParams;
    SharedPlayerObjectTemplate::install();
    ObjectTemplateList::assignBinding(SharedPlayerObjectTemplate::tag, create);
}

Object *ClientPlayerObjectTemplate::createObject() const
{
    return ClientObjectFactory::create(ClientObjectFactory::K_Player, this);   // object class of another library: operator new(0x6c0) + ctor
}
