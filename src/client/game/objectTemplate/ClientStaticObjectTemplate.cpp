// ClientStaticObjectTemplate.cpp -- generated code (createObject only).
#include "ClientStaticObjectTemplate.h"

#include "ClientObjectFactory.h"
#include "StaticObject.h"

namespace
{
    bool s_allowDefaultTemplateParams = false;
}

ClientStaticObjectTemplate::ClientStaticObjectTemplate(const std::string &filename) : SharedStaticObjectTemplate(filename)
{
}

ClientStaticObjectTemplate::~ClientStaticObjectTemplate()
{
}

bool ClientStaticObjectTemplate::getAllowDefaultTemplateParams()
{
    return s_allowDefaultTemplateParams;
}

ObjectTemplate *ClientStaticObjectTemplate::create(const std::string &filename)
{
    return new ClientStaticObjectTemplate(filename);
}

void ClientStaticObjectTemplate::install(bool allowDefaultTemplateParams)
{
    s_allowDefaultTemplateParams = allowDefaultTemplateParams;
    SharedStaticObjectTemplate::install();
    ObjectTemplateList::assignBinding(SharedStaticObjectTemplate::tag, create);
}

Object *ClientStaticObjectTemplate::createObject() const
{
    return new StaticObject(this);   // operator new(0x288) + ctor
}
