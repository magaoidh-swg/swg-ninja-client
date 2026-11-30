// XmlTreeDocumentList.h -- the cache of fetched XML documents, keyed by file name CRC.
#ifndef SWG_SHAREDXML_XMLTREEDOCUMENTLIST_H
#define SWG_SHAREDXML_XMLTREEDOCUMENTLIST_H

class CrcString;
class XmlTreeDocument;

class XmlTreeDocumentList
{
public:
    static void install();
    static void remove();
    static bool isInstalled();
    static XmlTreeDocument *fetch(CrcString const &fileName);
    static void stopTracking(XmlTreeDocument *document);
    static int getTrackedCount();
};

#endif
