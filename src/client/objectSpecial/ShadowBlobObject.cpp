// ShadowBlobObject.cpp -- see ShadowBlobObject.h.
#include "ShadowBlobObject.h"

#include "DPVS.h"
#include "RenderWorld.h"
#include "ShadowBlobManager.h"

ShadowBlobObject::ShadowBlobObject(float radius)
: Object(),
  m_radius(radius),
  m_dpvsRegionOfInfluence(nullptr)
{
    RenderWorld::addObjectNotifications(*this);
    m_dpvsRegionOfInfluence = RenderWorld::createRegionOfInfluence(this, radius);
}

ShadowBlobObject::~ShadowBlobObject()
{
    if (isInWorld())
        ShadowBlobObject::removeFromWorld();                 // a direct call
    if (m_dpvsRegionOfInfluence)
        m_dpvsRegionOfInfluence->release();                  // DPVS::ReferenceCount::release
}

void ShadowBlobObject::addToWorld()
{
    addDpvsObject(m_dpvsRegionOfInfluence);
    Object::addToWorld();
}

void ShadowBlobObject::removeFromWorld()
{
    removeDpvsObject(m_dpvsRegionOfInfluence);
    Object::removeFromWorld();
}

// an active shadow blob object is (un)registered when its region of influence is entered / left
void ShadowBlobObject::setRegionOfInfluenceEnabled(bool enabled) const
{
    if (isActive())
    {
        if (enabled)
            ShadowBlobManager::enableShadowBlobObject(*this);
        else
            ShadowBlobManager::disableShadowBlobObject(*this);
    }
}
