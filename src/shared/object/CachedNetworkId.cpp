// CachedNetworkId.cpp -- see CachedNetworkId.h.
#include "CachedNetworkId.h"

#include "NetworkIdManager.h"
#include "Object.h"

CachedNetworkId::CachedNetworkId() : m_id(), m_object() {}
CachedNetworkId::CachedNetworkId(const NetworkId &id) : m_id(id), m_object() {}
CachedNetworkId::CachedNetworkId(NetworkId::NetworkIdType value) : m_id(value), m_object() {}
CachedNetworkId::CachedNetworkId(const Object &object) : m_id(object.getNetworkId()), m_object(const_cast<Object *>(&object)) {}
CachedNetworkId::CachedNetworkId(const std::string &value) : m_id(value), m_object() {}
CachedNetworkId::CachedNetworkId(const CachedNetworkId &rhs) : m_id(rhs.m_id), m_object(rhs.m_object) {}
CachedNetworkId::~CachedNetworkId() {}

CachedNetworkId &CachedNetworkId::operator=(const CachedNetworkId &rhs)
{
    if (this != &rhs)
    {
        m_id = rhs.m_id;
        m_object = rhs.m_object.getPointer();
    }
    return *this;
}

CachedNetworkId &CachedNetworkId::operator=(const NetworkId &rhs)
{
    m_id = rhs;
    m_object = static_cast<Object *>(nullptr);
    return *this;
}

CachedNetworkId &CachedNetworkId::operator=(const Object &object)
{
    m_id = object.getNetworkId();
    m_object = const_cast<Object *>(&object);
    return *this;
}

Object *CachedNetworkId::getObject() const
{
    if (!m_id.isValid())
        return nullptr;
    Object *object = m_object.getPointer();
    if (!object)
    {
        object = NetworkIdManager::getObjectById(m_id);
        m_object = object;
    }
    return object;
}
