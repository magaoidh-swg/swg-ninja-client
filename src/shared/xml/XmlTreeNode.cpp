// XmlTreeNode.cpp -- see XmlTreeNode.h.
#include "XmlTreeNode.h"

#include "Fatal.h"

#include <cstdio>
#include <cstring>

bool XmlTreeNode::isNull() const { return m_treeNode == 0; }

bool XmlTreeNode::isElement() const { return m_treeNode != 0 && m_treeNode->type == XmlNode::NT_Element; }

bool XmlTreeNode::isText() const { return m_treeNode != 0 && m_treeNode->type == XmlNode::NT_Text; }

char const *XmlTreeNode::getName() const
{
    if (m_treeNode)
        return m_treeNode->name;
    return "<null tree node>";
}

void XmlTreeNode::assertIsElement(char const *elementName) const
{
    char const *const foundName = getName();
    if (!isElement())
        Fatal("expecting element named [%s], found non-element entity named [%s].", elementName ? elementName : "<null element name>", foundName);
    if (_stricmp(elementName, foundName) != 0)
        // the original passes only foundName for the two %s of this message (the second conversion reads stack garbage);
        // deliberate deviation: pass (expected, found) as the text intends
        Fatal("expecting element named [%s], found element named [%s] instead.", elementName, foundName);
}

XmlTreeNode XmlTreeNode::getNextSiblingElementNode() const
{
    if (!m_treeNode)
        return XmlTreeNode(0);
    XmlNode *n = m_treeNode->next;
    while (n && n->type != XmlNode::NT_Element)
        n = n->next;
    return XmlTreeNode(n);
}

XmlTreeNode XmlTreeNode::getFirstChildNode() const
{
    return XmlTreeNode(m_treeNode ? m_treeNode->children : 0);
}

XmlTreeNode XmlTreeNode::getFirstChildElementNode() const
{
    if (!m_treeNode)
        return XmlTreeNode(0);
    XmlNode *n = m_treeNode->children;
    while (n && n->type != XmlNode::NT_Element)
        n = n->next;
    return XmlTreeNode(n);
}

XmlTreeNode XmlTreeNode::getFirstChildTextNode() const
{
    if (!m_treeNode)
        return XmlTreeNode(0);
    XmlNode *n = m_treeNode->children;
    while (n && n->type != XmlNode::NT_Text)
        n = n->next;
    return XmlTreeNode(n);
}

XmlTreeNode XmlTreeNode::getElementAttributeValueNode(char const *attributeName, bool optional) const
{
    if (!isElement())
    {
        if (!optional)
        {
            if (m_treeNode)
                Fatal("getElementAttributeValueNode(): node [%s] is not an element.", m_treeNode->name);
            else
                Fatal("getElementAttributeValueNode(): node [%s] is not an element.", "<null node>");
        }
        return XmlTreeNode(0);
    }

    if (!attributeName)
    {
        if (!optional)
            Fatal("getElementAttributeValueNode(): attributeName is NULL.");
        return XmlTreeNode(0);
    }

    if (m_treeNode)
    {
        for (XmlNode *attribute = m_treeNode->properties; attribute; attribute = attribute->next)
            if (_stricmp(attributeName, attribute->name) == 0)
                return XmlTreeNode(attribute->children);
    }
    if (!optional)
        Fatal("getElementAttributeValueNode(): failed to find attribute [%s] on element node [%s].", attributeName, getName());
    return XmlTreeNode(0);
}

char const *XmlTreeNode::getTextValue() const
{
    if (isText() && m_treeNode)
        return m_treeNode->content;
    return 0;
}

bool XmlTreeNode::getElementAttributeAsBool(char const *attributeName, bool &value, bool optional) const
{
    XmlTreeNode const node = getElementAttributeValueNode(attributeName, optional);
    if (node.isNull())
        return false;
    char const *const text = node.getTextValue();
    if (!text)
        return false;
    if (_stricmp(text, "true") != 0 && std::memcmp(text, "1", 2) != 0)
        value = false;
    else
        value = true;
    return true;
}

bool XmlTreeNode::getElementAttributeAsFloat(char const *attributeName, float &value, bool optional) const
{
    XmlTreeNode const node = getElementAttributeValueNode(attributeName, optional);
    if (node.isNull())
    {
        if (!optional)
            Fatal("Attribute [%s] does not exist.", attributeName);
        return false;
    }
    char const *const text = node.getTextValue();
    if (!text)
        return false;
    if (std::sscanf(text, "%f", &value) == 1)
        return true;
    if (!optional)
        Fatal("could not convert [%s] into a float", text);
    return false;
}

bool XmlTreeNode::getElementAttributeAsInt(char const *attributeName, int &value, bool optional) const
{
    XmlTreeNode const node = getElementAttributeValueNode(attributeName, optional);
    if (node.isNull())
    {
        if (!optional)
            Fatal("Attribute [%s] does not exist.", attributeName);
        return false;
    }
    char const *const text = node.getTextValue();
    if (!text)
        return false;
    if (std::sscanf(text, "%d", &value) == 1)
        return true;
    if (!optional)
        Fatal("could not convert [%s] into an integer", text);
    return false;
}

bool XmlTreeNode::getElementAttributeAsString(char const *attributeName, std::string &value, bool optional) const
{
    XmlTreeNode const node = getElementAttributeValueNode(attributeName, optional);
    if (node.isNull())
        return false;
    char const *const text = node.getTextValue();
    if (!text)
        return false;   // the original runs strlen(NULL) here
    value.assign(text);
    return true;
}

XmlTreeNode XmlTreeNode::getChildNodeNamed(char const *name) const
{
    XmlTreeNode node = getFirstChildNode();
    if (node.isNull())
        return node;
    do
    {
        if (_stricmp(node.getName(), name) == 0)
            return node;
        node = node.getNextSiblingElementNode();
    } while (!node.isNull());
    return node;
}

XmlTreeNode XmlTreeNode::getChildElementNodeNamed(char const *name) const
{
    XmlTreeNode node = getFirstChildNode();
    if (node.isNull())
        return node;
    do
    {
        if (node.isElement() && _stricmp(node.getName(), name) == 0)
            return node;
        node = node.getNextSiblingElementNode();
    } while (!node.isNull());
    return node;
}

XmlTreeNode XmlTreeNode::getTextChildNodeNamed(char const *name) const
{
    XmlTreeNode const parent = getChildNodeNamed(name);
    if (!parent.isNull())
        return parent.getChildNodeNamed("text");
    return parent;
}
