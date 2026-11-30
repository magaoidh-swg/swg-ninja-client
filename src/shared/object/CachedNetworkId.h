// CachedNetworkId.h -- a NetworkId plus a watcher on the Object it names, resolved lazily through the NetworkIdManager.
//
#ifndef SWG_SHARED_OBJECT_CACHEDNETWORKID_H
#define SWG_SHARED_OBJECT_CACHEDNETWORKID_H

#include "NetworkId.h"
#include "Watcher.h"

#include <string>

class Object;

class CachedNetworkId
{
public:
    CachedNetworkId();
    explicit CachedNetworkId(const NetworkId &id);
    explicit CachedNetworkId(NetworkId::NetworkIdType value);
    explicit CachedNetworkId(const Object &object);
    explicit CachedNetworkId(const std::string &value);
    CachedNetworkId(const CachedNetworkId &rhs);
    ~CachedNetworkId();

    CachedNetworkId &operator=(const CachedNetworkId &rhs);
    CachedNetworkId &operator=(const NetworkId &rhs);
    CachedNetworkId &operator=(const Object &object);

    operator const NetworkId &() const { return m_id; }
    const NetworkId &getNetworkId() const { return m_id; }
    bool operator==(const NetworkId &id) const { return m_id == id; }
    bool operator!=(const NetworkId &id) const { return m_id != id; }
    bool operator<(const NetworkId &rhs) const { return m_id < rhs; }
    NetworkId::NetworkIdType getValue() const { return m_id.getValue(); }
    std::string getValueString() const { return m_id.getValueString(); }
    bool isValid() const { return m_id.isValid(); }

    Object *getObject() const;

private:
    NetworkId m_id;
    mutable Watcher<Object> m_object;
};

#endif
