// ClientTangibleObjectTemplate.cpp -- generated code (createObject only).
#include "ClientTangibleObjectTemplate.h"

#include "ClientObjectFactory.h"
#include "TangibleObject.h"
#include "ClientObjectTemplateTables.h"

namespace
{
    bool s_allowDefaultTemplateParams = false;
}

ClientTangibleObjectTemplate::ClientTangibleObjectTemplate(const std::string &filename) : SharedTangibleObjectTemplate(filename)
{
}

ClientTangibleObjectTemplate::~ClientTangibleObjectTemplate()
{
}

bool ClientTangibleObjectTemplate::getAllowDefaultTemplateParams()
{
    return s_allowDefaultTemplateParams;
}

ObjectTemplate *ClientTangibleObjectTemplate::create(const std::string &filename)
{
    return new ClientTangibleObjectTemplate(filename);
}

void ClientTangibleObjectTemplate::install(bool allowDefaultTemplateParams)
{
    s_allowDefaultTemplateParams = allowDefaultTemplateParams;
    SharedTangibleObjectTemplate::install();
    ObjectTemplateList::assignBinding(SharedTangibleObjectTemplate::tag, create);
    ClientObjectTemplateTables::loadComponentMap();   // ExitChain entry of ClientTangibleObjectTemplateNamespace::remove
}

Object *ClientTangibleObjectTemplate::createObject() const
{
    return new TangibleObject(this);   // operator new(0x3c8) + ctor
}
