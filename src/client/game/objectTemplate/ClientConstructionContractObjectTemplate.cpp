// ClientConstructionContractObjectTemplate.cpp -- generated code (createObject only).
#include "ClientConstructionContractObjectTemplate.h"

#include "ClientObjectFactory.h"

namespace
{
    bool s_allowDefaultTemplateParams = false;
}

ClientConstructionContractObjectTemplate::ClientConstructionContractObjectTemplate(const std::string &filename) : SharedConstructionContractObjectTemplate(filename)
{
}

ClientConstructionContractObjectTemplate::~ClientConstructionContractObjectTemplate()
{
}

bool ClientConstructionContractObjectTemplate::getAllowDefaultTemplateParams()
{
    return s_allowDefaultTemplateParams;
}

ObjectTemplate *ClientConstructionContractObjectTemplate::create(const std::string &filename)
{
    return new ClientConstructionContractObjectTemplate(filename);
}

void ClientConstructionContractObjectTemplate::install(bool allowDefaultTemplateParams)
{
    s_allowDefaultTemplateParams = allowDefaultTemplateParams;
    SharedConstructionContractObjectTemplate::install();
    ObjectTemplateList::assignBinding(SharedConstructionContractObjectTemplate::tag, create);
}

Object *ClientConstructionContractObjectTemplate::createObject() const
{
    return 0;   // xor eax,eax; ret -- construction contracts have no client object
}
