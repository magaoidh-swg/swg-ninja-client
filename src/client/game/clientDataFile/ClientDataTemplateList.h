// ClientDataTemplateList.h -- the registry of the loaded client data files (.cdf): DataResourceList<ClientDataFile> with the creation binding of the tag CLDF.
//
#ifndef SWG_CLIENT_GAME_CLIENTDATAFILE_CLIENTDATATEMPLATELIST_H
#define SWG_CLIENT_GAME_CLIENTDATAFILE_CLIENTDATATEMPLATELIST_H

#include "ClientDataFile.h"
#include "Tag.h"

#include <string>

class ClientDataTemplateList
{
public:
    typedef ClientDataFile *(*CreateDataResourceFunction)(const std::string &filename);

    static void install();
    static void remove();

    static void assignBinding(Tag tag, CreateDataResourceFunction createFunction);
    static void removeBinding(Tag tag);

    static const ClientDataFile *fetch(const std::string &filename);
    static const ClientDataFile *fetch(const char *filename);
    static void release(const ClientDataFile &clientDataFile);           // DataResourceList::release

    static bool isLoaded(const std::string &filename);
    static size_t getLoadedCount();
};

#endif
