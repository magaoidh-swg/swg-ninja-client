// ClientCreatureObjectTemplate.cpp -- generated code (createObject only).
#include "ClientCreatureObjectTemplate.h"

#include "ClientObjectFactory.h"

namespace
{
    bool s_allowDefaultTemplateParams = false;
}

ClientCreatureObjectTemplate::ClientCreatureObjectTemplate(const std::string &filename) : SharedCreatureObjectTemplate(filename)
{
}

ClientCreatureObjectTemplate::~ClientCreatureObjectTemplate()
{
}

bool ClientCreatureObjectTemplate::getAllowDefaultTemplateParams()
{
    return s_allowDefaultTemplateParams;
}

ObjectTemplate *ClientCreatureObjectTemplate::create(const std::string &filename)
{
    return new ClientCreatureObjectTemplate(filename);
}

void ClientCreatureObjectTemplate::install(bool allowDefaultTemplateParams)
{
    s_allowDefaultTemplateParams = allowDefaultTemplateParams;
    SharedCreatureObjectTemplate::install();
    ObjectTemplateList::assignBinding(SharedCreatureObjectTemplate::tag, create);
}

Object *ClientCreatureObjectTemplate::createObject() const
{
    return ClientObjectFactory::create(ClientObjectFactory::K_Creature, this);   // object class of another library: operator new(0x9b8) + ctor
}
