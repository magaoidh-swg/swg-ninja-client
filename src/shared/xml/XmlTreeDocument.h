// XmlTreeDocument.h -- a reference counted, file name keyed libxml2 document.
#ifndef SWG_SHAREDXML_XMLTREEDOCUMENT_H
#define SWG_SHAREDXML_XMLTREEDOCUMENT_H

#include "CrcStrings.h"
#include "XmlTreeNode.h"

class XmlTreeDocument : public PersistentCrcString
{
public:
    XmlTreeDocument(CrcString const &fileName, void *xmlDoc);
    virtual ~XmlTreeDocument();

    void fetch();
    void release();
    XmlTreeNode getRootNode() const;
    int getReferenceCount() const { return m_referenceCount; }

private:
    XmlTreeDocument(XmlTreeDocument const &);
    XmlTreeDocument &operator=(XmlTreeDocument const &);

    void *m_xmlDocument;       // +0x10
    int   m_referenceCount;    // +0x14
};

#if defined(_M_IX86)
static_assert(sizeof(XmlTreeDocument) == 0x18, "XmlTreeDocument is operator new(0x18) in the original");
#endif

#endif
