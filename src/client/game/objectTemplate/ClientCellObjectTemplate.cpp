// ClientCellObjectTemplate.cpp -- generated code (createObject only).
#include "ClientCellObjectTemplate.h"

#include "ClientObjectFactory.h"

namespace
{
    bool s_allowDefaultTemplateParams = false;
}

ClientCellObjectTemplate::ClientCellObjectTemplate(const std::string &filename) : SharedCellObjectTemplate(filename)
{
}

ClientCellObjectTemplate::~ClientCellObjectTemplate()
{
}

bool ClientCellObjectTemplate::getAllowDefaultTemplateParams()
{
    return s_allowDefaultTemplateParams;
}

ObjectTemplate *ClientCellObjectTemplate::create(const std::string &filename)
{
    return new ClientCellObjectTemplate(filename);
}

void ClientCellObjectTemplate::install(bool allowDefaultTemplateParams)
{
    s_allowDefaultTemplateParams = allowDefaultTemplateParams;
    SharedCellObjectTemplate::install();
    ObjectTemplateList::assignBinding(SharedCellObjectTemplate::tag, create);
}

Object *ClientCellObjectTemplate::createObject() const
{
    return ClientObjectFactory::create(ClientObjectFactory::K_Cell, this);   // object class of another library: operator new(0x2b0) + ctor
}
