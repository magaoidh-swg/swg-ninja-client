// ResourceContainerObject.cpp -- see ResourceContainerObject.h.
#include "ResourceContainerObject.h"

#include "ClientObjectExternals.h"
#include "Fatal.h"
#include "UnicodeUtils.h"

ResourceContainerObject::ResourceContainerObject(const SharedObjectTemplate *newTemplate)
    : TangibleObject(newTemplate), m_resourceType(), m_quantity(0), m_maxQuantity(0), m_resourceName(), m_parentName(), m_updateResourceTypeManager(true)
{
    m_resourceType.setSourceObject(this);   // +0x3ec
    addSharedVariable(m_quantity);          // +0x3f0
    addSharedVariable(m_resourceType);      // +0x3c8
    addSharedVariable_np(m_maxQuantity);    // +0x404
    addSharedVariable_np(m_parentName);     // +0x43c
    addSharedVariable_np(m_resourceName);   // +0x418
}

// an object that is in the world leaves it first (TangibleObject::removeFromWorld, called directly), then the members, then ~TangibleObject
ResourceContainerObject::~ResourceContainerObject()
{
    if (isInWorld())
        TangibleObject::removeFromWorld();
}

void ResourceContainerObject::Callbacks::ResourceChange::modified(ResourceContainerObject &target, const NetworkId &, const NetworkId &, bool) const
{
    target.m_updateResourceTypeManager = true;
}

// the icon of the container follows its resource type
float ResourceContainerObject::alter(float time)
{
    if (m_updateResourceTypeManager && isInitialized())
    {
        m_updateResourceTypeManager = false;
        if (m_resourceType.get() == NetworkId::cms_invalid)
            ClientObjectExternals::hooks().resourceContainerApplyIcon(*this, NetworkId::cms_invalid);   // the default texture "texture/ui_res_default.dds"
        else if (m_resourceName.get().empty())
        {
            Warning("ResourceContainerObject [%s] invalid resource name. type=[%s] name=[%s] parent=[%s]", getNetworkId().getValueString().c_str(),
                    m_resourceType.get().getValueString().c_str(), "", m_parentName.get().c_str());   // string
        }
        else if (m_parentName.get().empty())
        {
            Warning("ResourceContainerObject [%s] invalid parent.        type=[%s] name=[%s] parent=[%s]", getNetworkId().getValueString().c_str(),
                    m_resourceType.get().getValueString().c_str(), Unicode::wideToNarrow(m_resourceName.get()).c_str(), "");   // string
        }
        else
            ClientObjectExternals::hooks().resourceContainerApplyIcon(*this, m_resourceType.get());   // ResourceTypeManager lookup + Appearance::setTexture('RES0', texture)
    }
    return TangibleObject::alter(time);
}
