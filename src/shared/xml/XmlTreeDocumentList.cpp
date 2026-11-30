// XmlTreeDocumentList.cpp -- see XmlTreeDocumentList.h.
#include "XmlTreeDocumentList.h"

#include "AbstractFile.h"
#include "CrcString.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "LessPointerComparator.h"
#include "SetupSharedXml.h"
#include "TreeFile.h"
#include "XmlBackend.h"
#include "XmlTreeDocument.h"

#include <map>

namespace
{
    typedef std::map<CrcString const *, XmlTreeDocument *, LessPointerComparator> DocumentMap;
    DocumentMap *ms_documents;        // a function-local static map in the original, constructed
    bool         ms_installed;

    DocumentMap &documents()
    {
        if (!ms_documents)
            ms_documents = new DocumentMap();
        return *ms_documents;
    }
}

void XmlTreeDocumentList::install()
{
    if (ms_installed)
        Fatal("XmlTreeDocumentList already installed.");
    ms_installed = true;
    ExitChain::add(XmlTreeDocumentList::remove, "XmlTreeDocumentList", 0, false);
}

void XmlTreeDocumentList::remove()
{
    if (!ms_installed)
        Fatal("XmlTreeDocumentList not installed.");
    ms_installed = false;
    // the original then walks the remaining map nodes and does nothing with them
}

bool XmlTreeDocumentList::isInstalled() { return ms_installed; }

int XmlTreeDocumentList::getTrackedCount() { return ms_documents ? static_cast<int>(ms_documents->size()) : 0; }

XmlTreeDocument *XmlTreeDocumentList::fetch(CrcString const &fileName)
{
    if (!ms_installed)
        Fatal("XmlTreeDocumentList not installed.");

    DocumentMap &map = documents();
    CrcString const *const key = &fileName;
    DocumentMap::iterator const found = map.lower_bound(key);
    if (found != map.end() && !(fileName < *found->first))
    {
        if (!found->second)
            Fatal("XmlTreeDocumentList::fetch() found an entry for filename [%s] but the mapped document was NULL.", fileName.getString());
        found->second->fetch();
        return found->second;
    }

    char const *const name = fileName.getString();
    AbstractFile *const file = TreeFile::open(name, AbstractFile::PriorityData, false);
    if (!file)
        Fatal("XmlTreeDocumentList::fetch(): TreeFile::open() failed for filename [%s].", name);

    int const length = file->length();
    unsigned char *const buffer = file->readEntireFileAndClose();
    file->close();
    delete file;

    if (!SetupSharedXml::getBackend() || !SetupSharedXml::getBackend()->parseMemory)
        FoundationDebug::reportf(FoundationDebug::RF_log,
                                 "UNIMPLEMENTED: XmlTreeDocumentList::fetch: no libxml2 backend (xmlParseMemory, xmlMemSetup not bound); XML documents cannot be parsed\n");
    void *const xmlDoc = SetupSharedXml::getBackend() && SetupSharedXml::getBackend()->parseMemory
        ? SetupSharedXml::getBackend()->parseMemory(reinterpret_cast<char const *>(buffer), length)
        : 0;
    if (!xmlDoc)
        Fatal("xmlParseMemory() returned NULL when parsing contents of file [%s].", name);
    delete[] buffer;

    XmlTreeDocument *const document = new XmlTreeDocument(fileName, xmlDoc);
    document->fetch();
    CrcString const *const documentKey = document;
    if (!map.insert(std::make_pair(documentKey, document)).second)
        Fatal("XmlTreeDocumentList::fetch() failed to insert document filename [%s] into the map.", fileName.getString());
    return document;
}

void XmlTreeDocumentList::stopTracking(XmlTreeDocument *document)
{
    if (!ms_installed)
        Fatal("XmlTreeDocumentList not installed.");
    if (!document)
        Fatal("XmlTreeDocumentList::stopTracking(): null document passed in.");

    DocumentMap &map = documents();
    CrcString const *const key = document;
    DocumentMap::iterator const found = map.find(key);
    if (found == map.end())
        Fatal("XmlTreeDocumentList::stopTracking(): xml tree document [%s] not tracked.", document->getString());
    map.erase(found);
}
