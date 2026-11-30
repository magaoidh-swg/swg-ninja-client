// ClientMissionObjectTemplate.cpp -- generated code (createObject only).
#include "ClientMissionObjectTemplate.h"

#include "ClientObjectFactory.h"

namespace
{
    bool s_allowDefaultTemplateParams = false;
}

ClientMissionObjectTemplate::ClientMissionObjectTemplate(const std::string &filename) : SharedMissionObjectTemplate(filename)
{
}

ClientMissionObjectTemplate::~ClientMissionObjectTemplate()
{
}

bool ClientMissionObjectTemplate::getAllowDefaultTemplateParams()
{
    return s_allowDefaultTemplateParams;
}

ObjectTemplate *ClientMissionObjectTemplate::create(const std::string &filename)
{
    return new ClientMissionObjectTemplate(filename);
}

void ClientMissionObjectTemplate::install(bool allowDefaultTemplateParams)
{
    s_allowDefaultTemplateParams = allowDefaultTemplateParams;
    SharedMissionObjectTemplate::install();
    ObjectTemplateList::assignBinding(SharedMissionObjectTemplate::tag, create);
}

Object *ClientMissionObjectTemplate::createObject() const
{
    return ClientObjectFactory::create(ClientObjectFactory::K_Mission, this);   // the object class belongs to another library: operator new(0x520) + ctor
}
