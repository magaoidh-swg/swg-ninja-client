// ClientIntangibleObjectTemplate.cpp -- generated code (createObject only).
#include "ClientIntangibleObjectTemplate.h"

#include "ClientObjectFactory.h"
#include "IntangibleObject.h"

namespace
{
    bool s_allowDefaultTemplateParams = false;
}

ClientIntangibleObjectTemplate::ClientIntangibleObjectTemplate(const std::string &filename) : SharedIntangibleObjectTemplate(filename)
{
}

ClientIntangibleObjectTemplate::~ClientIntangibleObjectTemplate()
{
}

bool ClientIntangibleObjectTemplate::getAllowDefaultTemplateParams()
{
    return s_allowDefaultTemplateParams;
}

ObjectTemplate *ClientIntangibleObjectTemplate::create(const std::string &filename)
{
    return new ClientIntangibleObjectTemplate(filename);
}

void ClientIntangibleObjectTemplate::install(bool allowDefaultTemplateParams)
{
    s_allowDefaultTemplateParams = allowDefaultTemplateParams;
    SharedIntangibleObjectTemplate::install();
    ObjectTemplateList::assignBinding(SharedIntangibleObjectTemplate::tag, create);
}

Object *ClientIntangibleObjectTemplate::createObject() const
{
    return new IntangibleObject(this);   // operator new(0x2a0) + ctor
}
