// XmlTreeDocument.cpp -- see XmlTreeDocument.h.
#include "XmlTreeDocument.h"

#include "Fatal.h"
#include "SetupSharedXml.h"
#include "XmlBackend.h"
#include "XmlTreeDocumentList.h"

#include <string>

XmlTreeDocument::XmlTreeDocument(CrcString const &fileName, void *xmlDoc)
: PersistentCrcString(fileName),
  m_xmlDocument(xmlDoc),
  m_referenceCount(0)
{
    if (!xmlDoc)
        Fatal("XmlTreeDocument(): tried to construct with a NULL xmlDocument.");
}

XmlTreeDocument::~XmlTreeDocument()
{
    XmlBackend const *const backend = SetupSharedXml::getBackend();
    if (backend && backend->freeDoc)
        backend->freeDoc(m_xmlDocument);
    m_xmlDocument = 0;
}

void XmlTreeDocument::fetch()
{
    if (m_referenceCount < 0)
        Fatal("XmlTreeDocument::fetch(): invalid reference count handling, reference count=[%s].", std::to_string(m_referenceCount).c_str());
    ++m_referenceCount;
}

void XmlTreeDocument::release()
{
    if (m_referenceCount < 1)
        Fatal("XmlTreeDocument::release(): invalid reference count handling, reference count=[%s].", std::to_string(m_referenceCount).c_str());
    if (--m_referenceCount == 0)
    {
        XmlTreeDocumentList::stopTracking(this);
        delete this;
    }
}

XmlTreeNode XmlTreeDocument::getRootNode() const
{
    XmlBackend const *const backend = SetupSharedXml::getBackend();
    return XmlTreeNode(backend && backend->getRootElement ? backend->getRootElement(m_xmlDocument) : 0);
}
