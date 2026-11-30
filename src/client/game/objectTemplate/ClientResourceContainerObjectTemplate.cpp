// ClientResourceContainerObjectTemplate.cpp -- generated code (createObject only).
#include "ClientResourceContainerObjectTemplate.h"

#include "ClientObjectFactory.h"
#include "ResourceContainerObject.h"

namespace
{
    bool s_allowDefaultTemplateParams = false;
}

ClientResourceContainerObjectTemplate::ClientResourceContainerObjectTemplate(const std::string &filename) : SharedResourceContainerObjectTemplate(filename)
{
}

ClientResourceContainerObjectTemplate::~ClientResourceContainerObjectTemplate()
{
}

bool ClientResourceContainerObjectTemplate::getAllowDefaultTemplateParams()
{
    return s_allowDefaultTemplateParams;
}

ObjectTemplate *ClientResourceContainerObjectTemplate::create(const std::string &filename)
{
    return new ClientResourceContainerObjectTemplate(filename);
}

void ClientResourceContainerObjectTemplate::install(bool allowDefaultTemplateParams)
{
    s_allowDefaultTemplateParams = allowDefaultTemplateParams;
    SharedResourceContainerObjectTemplate::install();
    ObjectTemplateList::assignBinding(SharedResourceContainerObjectTemplate::tag, create);
}

Object *ClientResourceContainerObjectTemplate::createObject() const
{
    return new ResourceContainerObject(this);   // operator new(0x468) + ctor
}
