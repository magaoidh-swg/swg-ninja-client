// ClientObjectTemplate.cpp -- generated code (createObject only).
#include "ClientObjectTemplate.h"

#include "ClientObjectFactory.h"
#include "ClientObject.h"

namespace
{
    bool s_allowDefaultTemplateParams = false;
}

ClientObjectTemplate::ClientObjectTemplate(const std::string &filename) : SharedObjectTemplate(filename)
{
}

ClientObjectTemplate::~ClientObjectTemplate()
{
}

bool ClientObjectTemplate::getAllowDefaultTemplateParams()
{
    return s_allowDefaultTemplateParams;
}

ObjectTemplate *ClientObjectTemplate::create(const std::string &filename)
{
    return new ClientObjectTemplate(filename);
}

void ClientObjectTemplate::install(bool allowDefaultTemplateParams)
{
    s_allowDefaultTemplateParams = allowDefaultTemplateParams;
    SharedObjectTemplate::install();
    ObjectTemplateList::assignBinding(SharedObjectTemplate::tag, create);
}

Object *ClientObjectTemplate::createObject() const
{
    return new ClientObject(this);   // operator new(0x288) + ClientObject ctor
}
