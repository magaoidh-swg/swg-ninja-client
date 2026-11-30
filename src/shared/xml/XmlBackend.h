// XmlBackend.h -- the five libxml2 entry points the retail sharedXml calls, as an injectable table.
#ifndef SWG_SHAREDXML_XMLBACKEND_H
#define SWG_SHAREDXML_XMLBACKEND_H

#include <cstddef>

struct XmlNode;

struct XmlBackend
{
    typedef void *(*MallocFunction)(size_t);
    typedef void (*FreeFunction)(void *);
    typedef void *(*ReallocFunction)(void *, size_t);
    typedef char *(*StrdupFunction)(const char *);

    int      (*memSetup)(FreeFunction, MallocFunction, ReallocFunction, StrdupFunction);   // xmlMemSetup: 0 on success
    void    *(*parseMemory)(const char *buffer, int size);                                 // xmlParseMemory: xmlDoc * or NULL
    void     (*freeDoc)(void *doc);                                                        // xmlFreeDoc
    XmlNode *(*getRootElement)(void *doc);                                                 // xmlDocGetRootElement
    void     (*cleanupParser)();                                                           // xmlCleanupParser
};

#endif
