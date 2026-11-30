// XmlTreeNode.h -- thin wrapper over a libxml2 xmlNode pointer (sizeof == 4).
#ifndef SWG_SHAREDXML_XMLTREENODE_H
#define SWG_SHAREDXML_XMLTREENODE_H

#include "XmlNode.h"

#include <string>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class XmlTreeNode
{
public:
    explicit XmlTreeNode(XmlNode *treeNode) : m_treeNode(treeNode) {}

    bool isNull() const;
    bool isElement() const;
    bool isText() const;
    void assertIsElement(char const *elementName) const;
    char const *getName() const;

    XmlTreeNode getNextSiblingElementNode() const;
    XmlTreeNode getFirstChildNode() const;
    XmlTreeNode getFirstChildElementNode() const;
    XmlTreeNode getFirstChildTextNode() const;

    XmlTreeNode getElementAttributeValueNode(char const *attributeName, bool optional) const;
    bool getElementAttributeAsBool(char const *attributeName, bool &value, bool optional) const;
    bool getElementAttributeAsFloat(char const *attributeName, float &value, bool optional) const;
    bool getElementAttributeAsInt(char const *attributeName, int &value, bool optional) const;
    bool getElementAttributeAsString(char const *attributeName, std::string &value, bool optional) const;

    char const *getTextValue() const;

    XmlTreeNode getChildNodeNamed(char const *name) const;
    XmlTreeNode getChildElementNodeNamed(char const *name) const;
    XmlTreeNode getTextChildNodeNamed(char const *name) const;

    XmlNode *getRawNode() const { return m_treeNode; }

private:
    XmlNode *m_treeNode;
};

SWG_PORTABLE_LAYOUT(sizeof(XmlTreeNode) == sizeof(void *), "XmlTreeNode is one pointer");

#endif
