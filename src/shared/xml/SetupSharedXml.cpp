// SetupSharedXml.cpp -- see SetupSharedXml.h.
#include "SetupSharedXml.h"

#include "ExitChain.h"
#include "Fatal.h"
#include "InstallTimer.h"
#include "XmlTreeDocumentList.h"

#include <cstdlib>
#include <cstring>

namespace
{
    bool ms_installed;
    XmlBackend ms_backend;               // the injected libxml2 entry points
    bool ms_haveBackend;
}

void *SetupSharedXml::malloc(size_t size) { return std::malloc(size); }

void SetupSharedXml::free(void *pointer) { std::free(pointer); }

void *SetupSharedXml::realloc(void *pointer, size_t size) { return std::realloc(pointer, size); }

char *SetupSharedXml::strdup(char const *string)
{
    if (!string)
        return 0;
    size_t const length = std::strlen(string) + 1;
    char *const copy = static_cast<char *>(std::malloc(length));
    if (copy)
        std::memcpy(copy, string, length);
    return copy;
}

void SetupSharedXml::install(XmlBackend const *backend)
{
    InstallTimer const installTimer("SetupSharedXml::install");

    if (ms_installed)
        Fatal("SetupSharedXml already installed.");

    if (backend)
    {
        ms_backend = *backend;
        ms_haveBackend = true;
    }
    else
        ms_haveBackend = false;
    // without a libxml2 backend (libxml2 is not vendored: class b) the install itself is complete -- xmlMemSetup has nothing to configure; the missing
    // parser is reported where it matters, by XmlTreeDocumentList::fetch (UNIMPLEMENTED, then the original's Fatal) the first time a document is requested.

    int const result = (ms_haveBackend && ms_backend.memSetup)
        ? ms_backend.memSetup(&SetupSharedXml::free, &SetupSharedXml::malloc, &SetupSharedXml::realloc, &SetupSharedXml::strdup)
        : 0;
    if (result != 0)
        Fatal("sharedXml failed to install memory handlers with error code [%d].", result);

    XmlTreeDocumentList::install();
    ms_installed = true;
    ExitChain::add(SetupSharedXml::remove, "SetupSharedXml", 0, false);
}

void SetupSharedXml::remove()
{
    if (!ms_installed)
        Fatal("SetupSharedXml not installed.");
    ms_installed = false;
    if (ms_haveBackend && ms_backend.cleanupParser)
        ms_backend.cleanupParser();   // tail jump to xmlCleanupParser
}

bool SetupSharedXml::isInstalled() { return ms_installed; }

XmlBackend const *SetupSharedXml::getBackend() { return ms_haveBackend ? &ms_backend : 0; }
