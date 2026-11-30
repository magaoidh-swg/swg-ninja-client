// SetupSharedXml.h -- sharedXml installation.
#ifndef SWG_SHAREDXML_SETUPSHAREDXML_H
#define SWG_SHAREDXML_SETUPSHAREDXML_H

#include "XmlBackend.h"

class SetupSharedXml
{
public:
    static void install(XmlBackend const *backend);
    static void remove();
    static bool isInstalled();
    static XmlBackend const *getBackend();

    // the memory handlers handed to xmlMemSetup
    static void *malloc(size_t size);
    static void free(void *pointer);
    static void *realloc(void *pointer, size_t size);
    static char *strdup(char const *string);
};

#endif
