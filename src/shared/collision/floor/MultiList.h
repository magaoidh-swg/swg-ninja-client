// MultiList.h -- two-colour doubly linked lists: one node belongs to a red list and a blue list at the same time (used to link
// footprints and floors).
#ifndef SWG_SHARED_COLLISION_FLOOR_MULTILIST_H
#define SWG_SHARED_COLLISION_FLOOR_MULTILIST_H

#include "BaseClass.h"
#include "../../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class MultiListNode;

class MultiListHandle
{
public:
    MultiListHandle(BaseClass *object, int color);
    virtual ~MultiListHandle();

    MultiListNode *getHead() { return m_head; }
    const MultiListNode *getHead() const { return m_head; }
    int getColor() const { return m_color; }
    BaseClass *getObject() { return m_object; }
    const BaseClass *getObject() const { return m_object; }

    void connectTo(MultiListHandle &handle, BaseClass *data);
    bool disconnect(MultiListHandle &handle);
    bool isConnected() const { return m_head != nullptr; }

    void erase(MultiListNode *node);
    void clear();

    bool isEmpty() const { return m_head == nullptr; }
    MultiListNode *find(MultiListHandle &testHandle);
    const MultiListNode *find(const MultiListHandle &testHandle) const;

protected:
    MultiListNode *detachHead();
    MultiListHandle *detach();
    MultiListNode *detach(MultiListNode *node);
    void insert(MultiListNode *node);
    void insert(MultiListNode *node, MultiListNode *prev, MultiListNode *next);
    MultiListNode *createNode(BaseClass *data) const;
    void destroyNode(MultiListNode *node) const;
    void destroyNodes();

private:
    friend class MultiListNode;

    int m_color;
    BaseClass *m_object;
    MultiListNode *m_head;
    MultiListNode *m_tail;

    MultiListHandle(const MultiListHandle &);
    MultiListHandle &operator=(const MultiListHandle &);
};

class MultiListNode
{
public:
    MultiListNode();
    virtual ~MultiListNode();

    MultiListNode *getNext(int color) { return m_next[color]; }
    const MultiListNode *getNext(int color) const { return m_next[color]; }
    BaseClass *getObject(int color) { return m_list[color] ? m_list[color]->getObject() : nullptr; }
    const BaseClass *getObject(int color) const { return m_list[color] ? m_list[color]->getObject() : nullptr; }
    BaseClass *getData() { return m_data; }
    const BaseClass *getData() const { return m_data; }
    void swapNext(int color);

protected:
    MultiListNode *detach();
    void detach(int color);
    void setData(BaseClass *data);

    friend class MultiListHandle;
    enum { nColors = 2 };
    MultiListNode *m_next[nColors];
    MultiListNode *m_prev[nColors];
    MultiListHandle *m_list[nColors];
    BaseClass *m_data;

private:
    MultiListNode(const MultiListNode &);
    MultiListNode &operator=(const MultiListNode &);
};

SWG_ORIGINAL_LAYOUT(sizeof(MultiListHandle) == 0x14, "MultiListHandle layout recovered");
SWG_ORIGINAL_LAYOUT(sizeof(MultiListNode) == 0x20, "MultiListNode layout recovered");

// iterators over the objects / data hanging on the other colour of a list (T is the derived type of the other side's objects)
template <class T>
class MultiListIterator
{
public:
    explicit MultiListIterator(MultiListHandle &handle)
    {
        m_node = handle.getHead();
        m_iterateColor = handle.getColor();
        m_valueColor = (m_iterateColor == 0) ? 1 : 0;
    }
    T *operator*() { return m_node ? static_cast<T *>(m_node->getObject(m_valueColor)) : nullptr; }
    explicit operator bool() const { return m_node != nullptr; }
    void operator++()
    {
        if (m_node)
            m_node = m_node->getNext(m_iterateColor);
    }

private:
    MultiListNode *m_node;
    int m_iterateColor;
    int m_valueColor;
    MultiListIterator();
    MultiListIterator(const MultiListIterator &);
    MultiListIterator &operator=(const MultiListIterator &);
};

template <class T>
class MultiListConstIterator
{
public:
    explicit MultiListConstIterator(const MultiListHandle &handle)
    {
        m_node = handle.getHead();
        m_iterateColor = handle.getColor();
        m_valueColor = (m_iterateColor == 0) ? 1 : 0;
    }
    const T *operator*() { return m_node ? static_cast<const T *>(m_node->getObject(m_valueColor)) : nullptr; }
    explicit operator bool() const { return m_node != nullptr; }
    void operator++()
    {
        if (m_node)
            m_node = m_node->getNext(m_iterateColor);
    }

private:
    const MultiListNode *m_node;
    int m_iterateColor;
    int m_valueColor;
    MultiListConstIterator();
    MultiListConstIterator(const MultiListConstIterator &);
    MultiListConstIterator &operator=(const MultiListConstIterator &);
};

template <class T>
class MultiListDataIterator
{
public:
    MultiListDataIterator() : m_node(nullptr), m_color(-1) {}
    explicit MultiListDataIterator(MultiListHandle &handle) : m_node(handle.getHead()), m_color(handle.getColor()) {}
    T *operator*() const { return m_node ? static_cast<T *>(m_node->getData()) : nullptr; }
    explicit operator bool() const { return m_node != nullptr; }
    void operator++()
    {
        if (m_node)
            m_node = m_node->getNext(m_color);
    }
    MultiListNode *getNode() { return m_node; }

private:
    MultiListNode *m_node;
    int m_color;
};

template <class T>
class MultiListConstDataIterator
{
public:
    MultiListConstDataIterator() : m_node(nullptr), m_color(-1) {}
    explicit MultiListConstDataIterator(const MultiListHandle &handle) : m_node(handle.getHead()), m_color(handle.getColor()) {}
    const T *operator*() const { return m_node ? static_cast<const T *>(m_node->getData()) : nullptr; }
    explicit operator bool() const { return m_node != nullptr; }
    void operator++()
    {
        if (m_node)
            m_node = m_node->getNext(m_color);
    }

private:
    const MultiListNode *m_node;
    int m_color;
};

#endif
