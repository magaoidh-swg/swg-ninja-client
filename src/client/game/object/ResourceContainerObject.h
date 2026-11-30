// ResourceContainerObject.h -- a tangible object that holds a quantity of one resource type.
//
#ifndef SWG_CLIENT_GAME_OBJECT_RESOURCECONTAINEROBJECT_H
#define SWG_CLIENT_GAME_OBJECT_RESOURCECONTAINEROBJECT_H

#include "TangibleObject.h"

class ResourceContainerObject : public TangibleObject
{
public:
    explicit ResourceContainerObject(const SharedObjectTemplate *newTemplate);
    virtual ~ResourceContainerObject();

    virtual float alter(float time);

    const NetworkId &getResourceType() const { return m_resourceType.get(); }
    int getQuantity() const { return m_quantity.get(); }
    int getMaxQuantity() const { return m_maxQuantity.get(); }
    const Unicode::String &getResourceName() const { return m_resourceName.get(); }
    const std::string &getParentName() const { return m_parentName.get(); }
    bool getUpdateResourceTypeManager() const { return m_updateResourceTypeManager; }

private:
    ResourceContainerObject(const ResourceContainerObject &);
    ResourceContainerObject &operator=(const ResourceContainerObject &);

    struct Callbacks
    {
        struct ResourceChange
        {
            // set / unpack / unpackDelta: m_updateResourceTypeManager = true when the value changed
            void modified(ResourceContainerObject &target, const NetworkId &oldValue, const NetworkId &value, bool isLocal) const;
        };
    };

    Archive::AutoDeltaVariableCallback<NetworkId, Callbacks::ResourceChange, ResourceContainerObject> m_resourceType;   // +0x3c8
    Archive::AutoDeltaVariable<int> m_quantity;               // +0x3f0
    Archive::AutoDeltaVariable<int> m_maxQuantity;            // +0x404
    Archive::AutoDeltaVariable<Unicode::String> m_resourceName;   // +0x418
    Archive::AutoDeltaVariable<std::string> m_parentName;     // +0x43c
    bool m_updateResourceTypeManager;                         // +0x460
};

#endif
