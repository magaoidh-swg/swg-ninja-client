// ClientWaypointObjectTemplate.cpp -- generated code (createObject only).
#include "ClientWaypointObjectTemplate.h"

#include "ClientObjectFactory.h"
#include "ClientWaypointObject.h"

namespace
{
    bool s_allowDefaultTemplateParams = false;
}

ClientWaypointObjectTemplate::ClientWaypointObjectTemplate(const std::string &filename) : SharedWaypointObjectTemplate(filename)
{
}

ClientWaypointObjectTemplate::~ClientWaypointObjectTemplate()
{
}

bool ClientWaypointObjectTemplate::getAllowDefaultTemplateParams()
{
    return s_allowDefaultTemplateParams;
}

ObjectTemplate *ClientWaypointObjectTemplate::create(const std::string &filename)
{
    return new ClientWaypointObjectTemplate(filename);
}

void ClientWaypointObjectTemplate::install(bool allowDefaultTemplateParams)
{
    s_allowDefaultTemplateParams = allowDefaultTemplateParams;
    SharedWaypointObjectTemplate::install();
    ObjectTemplateList::assignBinding(SharedWaypointObjectTemplate::tag, create);
}

Object *ClientWaypointObjectTemplate::createObject() const
{
    return new ClientWaypointObject(this);   // operator new(0x3c8) + ctor
}
