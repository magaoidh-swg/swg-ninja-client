// ClientInstallationObjectTemplate.cpp -- generated code (createObject only).
#include "ClientInstallationObjectTemplate.h"

#include "ClientObjectFactory.h"
#include "InstallationObject.h"

namespace
{
    bool s_allowDefaultTemplateParams = false;
}

ClientInstallationObjectTemplate::ClientInstallationObjectTemplate(const std::string &filename) : SharedInstallationObjectTemplate(filename)
{
}

ClientInstallationObjectTemplate::~ClientInstallationObjectTemplate()
{
}

bool ClientInstallationObjectTemplate::getAllowDefaultTemplateParams()
{
    return s_allowDefaultTemplateParams;
}

ObjectTemplate *ClientInstallationObjectTemplate::create(const std::string &filename)
{
    return new ClientInstallationObjectTemplate(filename);
}

void ClientInstallationObjectTemplate::install(bool allowDefaultTemplateParams)
{
    s_allowDefaultTemplateParams = allowDefaultTemplateParams;
    SharedInstallationObjectTemplate::install();
    ObjectTemplateList::assignBinding(SharedInstallationObjectTemplate::tag, create);
}

Object *ClientInstallationObjectTemplate::createObject() const
{
    InstallationObject *const object = new InstallationObject(this);   // operator new(0x410) + ctor
    ClientObjectFactory::applyInstallationStructureFootprint(*object, *this);   // rest: footprint notification + outline child object
    return object;
}
