// CuiIconManagerObjectProperties.cpp -- see CuiIconManagerObjectProperties.h.
#include "CuiIconManagerObjectProperties.h"

#include "ClientObject.h"
#include "ResourceContainerObject.h"
#include "TangibleObject.h"
#include "VolumeContainer.h"

namespace
{
    const unsigned long kResourceContainerObjectTag = 0x52434354;   // 'RCCT' (SharedResourceContainerObjectTemplate_tag)
}

CuiIconManagerObjectProperties::CuiIconManagerObjectProperties()
: m_damageTaken(-1), m_maxHitpoints(-1), m_condition(-1), m_count(-1), m_content(-1), m_contentMax(-1)
{
}

CuiIconManagerObjectProperties::CuiIconManagerObjectProperties(const ClientObject &obj)
: m_damageTaken(-1), m_maxHitpoints(-1), m_condition(-1), m_count(-1), m_content(-1), m_contentMax(-1)
{
    updateFromObject(obj);
}

void CuiIconManagerObjectProperties::updateFromObject(const ClientObject &obj)
{
    const TangibleObject *const tangible = obj.asTangibleObject();
    if (!tangible)
        return;

    m_damageTaken = tangible->getDamageTaken();
    m_maxHitpoints = tangible->getMaxHitPoints();
    m_condition = static_cast<int>(tangible->getCondition());       // +0x38C
    m_count = tangible->getCount();                                 // +0x378

    if (static_cast<unsigned long>(tangible->getObjectType()) == kResourceContainerObjectTag)
    {
        const ResourceContainerObject *const rc = static_cast<const ResourceContainerObject *>(tangible);
        m_content = rc->getQuantity();
        m_contentMax = rc->getMaxQuantity();
    }

    const VolumeContainer *const volumeContainer = static_cast<const VolumeContainer *>(tangible->getVolumeContainerProperty());
    if (volumeContainer)
    {
        m_content = volumeContainer->getCurrentVolume();            // +0x20
        m_contentMax = volumeContainer->getTotalVolume();           // +0x24
    }
}

bool CuiIconManagerObjectProperties::operator==(const CuiIconManagerObjectProperties &rhs) const
{
    return m_damageTaken == rhs.m_damageTaken && m_maxHitpoints == rhs.m_maxHitpoints && m_condition == rhs.m_condition && m_count == rhs.m_count &&
           m_content == rhs.m_content && m_contentMax == rhs.m_contentMax;
}

bool CuiIconManagerObjectProperties::updateAndCompareFromObject(const ClientObject &obj)
{
    const CuiIconManagerObjectProperties fresh(obj);
    const bool changed = !(fresh == *this);
    *this = fresh;
    return changed;
}
