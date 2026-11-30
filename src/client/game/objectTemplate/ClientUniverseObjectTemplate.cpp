// ClientUniverseObjectTemplate.cpp -- generated code (createObject only).
#include "ClientUniverseObjectTemplate.h"

#include "ClientObjectFactory.h"
#include "UniverseObject.h"

namespace
{
    bool s_allowDefaultTemplateParams = false;
}

ClientUniverseObjectTemplate::ClientUniverseObjectTemplate(const std::string &filename) : SharedUniverseObjectTemplate(filename)
{
}

ClientUniverseObjectTemplate::~ClientUniverseObjectTemplate()
{
}

bool ClientUniverseObjectTemplate::getAllowDefaultTemplateParams()
{
    return s_allowDefaultTemplateParams;
}

ObjectTemplate *ClientUniverseObjectTemplate::create(const std::string &filename)
{
    return new ClientUniverseObjectTemplate(filename);
}

void ClientUniverseObjectTemplate::install(bool allowDefaultTemplateParams)
{
    s_allowDefaultTemplateParams = allowDefaultTemplateParams;
    SharedUniverseObjectTemplate::install();
    ObjectTemplateList::assignBinding(SharedUniverseObjectTemplate::tag, create);
}

Object *ClientUniverseObjectTemplate::createObject() const
{
    return new UniverseObject(this);   // operator new(0x288) + ctor
}
