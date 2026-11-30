// XmlNode.h -- the binary layout of libxml2 2.6.x's xmlNode / xmlAttr, as read by XmlTreeNode.
#ifndef SWG_SHAREDXML_XMLNODE_H
#define SWG_SHAREDXML_XMLNODE_H

#include <cstddef>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

struct XmlNode
{
    enum NodeType { NT_Element = 1, NT_Attribute = 2, NT_Text = 3 };

    void           *_private;     // +0x00
    int             type;         // +0x04
    const char     *name;         // +0x08
    XmlNode        *children;     // +0x0c
    XmlNode        *last;         // +0x10
    XmlNode        *parent;       // +0x14
    XmlNode        *next;         // +0x18
    XmlNode        *prev;         // +0x1c
    void           *doc;          // +0x20
    void           *ns;           // +0x24
    char           *content;      // +0x28
    XmlNode        *properties;   // +0x2c
    void           *nsDef;        // +0x30
    void           *psvi;         // +0x34
    unsigned short  line;         // +0x38
    unsigned short  extra;        // +0x3a
};

SWG_ORIGINAL_LAYOUT(offsetof(XmlNode, type) == 0x04 && offsetof(XmlNode, name) == 0x08 && offsetof(XmlNode, children) == 0x0c, "xmlNode layout");
SWG_ORIGINAL_LAYOUT(offsetof(XmlNode, next) == 0x18 && offsetof(XmlNode, content) == 0x28 && offsetof(XmlNode, properties) == 0x2c, "xmlNode layout");
SWG_ORIGINAL_LAYOUT(sizeof(XmlNode) == 0x3c, "xmlNode is 60 bytes in libxml2 2.6");

#endif
