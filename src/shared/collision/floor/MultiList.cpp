// MultiList.cpp -- see MultiList.h.
#include "MultiList.h"

MultiListHandle::MultiListHandle(BaseClass *object, int color) : m_color(color), m_object(object), m_head(nullptr), m_tail(nullptr) {}

MultiListHandle::~MultiListHandle()
{
    detach();
    m_object = nullptr;
    m_head = nullptr;
    m_tail = nullptr;
}

// destroy every node still hanging on this handle
MultiListHandle *MultiListHandle::detach()
{
    destroyNodes();
    return this;
}

void MultiListHandle::clear() { detach(); }

// detach the node from both lists and delete it
void MultiListHandle::erase(MultiListNode *node)
{
    node->detach();
    destroyNode(node);
}

MultiListNode *MultiListHandle::detachHead() { return m_head ? m_head->detach() : nullptr; }

// link `node` between prev and next of this list (first detaching it from its current list of this colour)
void MultiListHandle::insert(MultiListNode *node, MultiListNode *prev, MultiListNode *next)
{
    node->detach(m_color);
    node->m_prev[m_color] = prev;
    node->m_next[m_color] = next;
    if (prev)
        prev->m_next[m_color] = node;
    if (next)
        next->m_prev[m_color] = node;
    node->m_list[m_color] = this;
    if (m_head == next)
        m_head = node;
    if (m_tail == prev)
        m_tail = node;
}

void MultiListHandle::insert(MultiListNode *node) { insert(node, nullptr, m_head); }

// a new node carrying `data` becomes part of both lists
void MultiListHandle::connectTo(MultiListHandle &handle, BaseClass *data)
{
    MultiListNode *newNode = createNode(data);
    insert(newNode);
    handle.insert(newNode);
}

MultiListNode *MultiListHandle::detach(MultiListNode *node)
{
    if (node)
    {
        MultiListNode *next = node->m_next[m_color];
        MultiListNode *prev = node->m_prev[m_color];
        if (next)
            next->m_prev[m_color] = prev;
        if (prev)
            prev->m_next[m_color] = next;
        if (m_head == node)
            m_head = next;
        if (m_tail == node)
            m_tail = prev;
        node->m_next[m_color] = nullptr;
        node->m_prev[m_color] = nullptr;
        node->m_list[m_color] = nullptr;
    }
    return node;
}

bool MultiListHandle::disconnect(MultiListHandle &handle)
{
    MultiListNode *deadNode = find(handle);
    if (deadNode)
    {
        deadNode->detach();
        destroyNode(deadNode);
        return true;
    }
    return false;
}

// the node of this list that is also on `testHandle`
MultiListNode *MultiListHandle::find(MultiListHandle &testHandle)
{
    MultiListNode *cursor = m_head;
    while (cursor)
    {
        if (cursor->m_list[testHandle.m_color] == &testHandle)
            return cursor;
        cursor = cursor->m_next[m_color];
    }
    return nullptr;
}

const MultiListNode *MultiListHandle::find(const MultiListHandle &testHandle) const
{
    const MultiListNode *cursor = m_head;
    while (cursor)
    {
        if (cursor->m_list[testHandle.m_color] == &testHandle)
            return cursor;
        cursor = cursor->m_next[m_color];
    }
    return nullptr;
}

MultiListNode *MultiListHandle::createNode(BaseClass *data) const
{
    MultiListNode *newNode = new MultiListNode();
    newNode->setData(data);
    return newNode;
}

void MultiListHandle::destroyNode(MultiListNode *node) const { delete node; }

void MultiListHandle::destroyNodes()
{
    while (m_head)
    {
        MultiListNode *deadNode = m_head->detach();
        destroyNode(deadNode);
    }
}

MultiListNode::MultiListNode() : m_data(nullptr)
{
    for (int i = 0; i < nColors; ++i)
    {
        m_next[i] = nullptr;
        m_prev[i] = nullptr;
        m_list[i] = nullptr;
    }
}

MultiListNode::~MultiListNode()
{
    detach();
    BaseClass *data = m_data;
    m_data = nullptr;
    delete data;
}

MultiListNode *MultiListNode::detach()
{
    for (int i = 0; i < nColors; ++i)
        detach(i);
    return this;
}

void MultiListNode::detach(int color)
{
    if (m_list[color])
        m_list[color]->detach(this);
}

void MultiListNode::setData(BaseClass *data)
{
    if (m_data == data)
        return;
    BaseClass *deadData = m_data;
    m_data = nullptr;
    delete deadData;
    m_data = data;
}

void MultiListNode::swapNext(int color)
{
    if (!m_next[color])
        return;
    MultiListNode *a = this;
    MultiListNode *b = m_next[color];
    MultiListNode *prev = a->m_prev[color];
    MultiListNode *next = b->m_next[color];
    b->m_prev[color] = prev;
    b->m_next[color] = a;
    a->m_prev[color] = b;
    a->m_next[color] = next;
}
