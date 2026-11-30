// see ClientDataTemplateList.h
// ClientDataTemplateList.cpp -- DataResourceList<ClientDataFile> (the STLport map instantiations of the original are the std maps of DataResourceList.h).
#include "ClientDataTemplateList.h"

#include "DataResourceList.h"

typedef DataResourceList<ClientDataFile> ClientDataTemplateListDataResourceList;

void ClientDataTemplateList::install()
{
    ClientDataTemplateListDataResourceList::install();
}

void ClientDataTemplateList::remove()
{
    ClientDataTemplateListDataResourceList::remove();
}

void ClientDataTemplateList::assignBinding(Tag tag, CreateDataResourceFunction createFunction)
{
    ClientDataTemplateListDataResourceList::registerTemplate(tag, createFunction);
}

void ClientDataTemplateList::removeBinding(Tag tag)
{
    ClientDataTemplateListDataResourceList::removeBinding(tag);
}

const ClientDataFile *ClientDataTemplateList::fetch(const std::string &filename)
{
    return ClientDataTemplateListDataResourceList::fetch(filename);
}

const ClientDataFile *ClientDataTemplateList::fetch(const char *filename)
{
    return ClientDataTemplateListDataResourceList::fetch(filename);
}

void ClientDataTemplateList::release(const ClientDataFile &clientDataFile)
{
    ClientDataTemplateListDataResourceList::release(clientDataFile);
}

bool ClientDataTemplateList::isLoaded(const std::string &filename)
{
    return ClientDataTemplateListDataResourceList::isLoaded(filename);
}

size_t ClientDataTemplateList::getLoadedCount()
{
    return ClientDataTemplateListDataResourceList::loadedCount();
}
