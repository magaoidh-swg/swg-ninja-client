// ShadowBlobObject.h -- the object a skeletal creature carries to project its simple (blob) shadow: it has a DPVS region of influence of the shadow radius; while the region
// is entered the object is registered with the ShadowBlobManager, which asks every shadow receiving appearance to render a blob for it.
//
#ifndef SWG_CLIENT_OBJECTSPECIAL_SHADOWBLOBOBJECT_H
#define SWG_CLIENT_OBJECTSPECIAL_SHADOWBLOBOBJECT_H

#include "Object.h"
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

namespace DPVS { class RegionOfInfluence; }

class ShadowBlobObject : public Object
{
public:
    explicit ShadowBlobObject(float radius);
    virtual ~ShadowBlobObject();

    virtual void addToWorld();
    virtual void removeFromWorld();
    virtual void setRegionOfInfluenceEnabled(bool enabled) const;

    float getRadius() const { return m_radius; }
    DPVS::RegionOfInfluence *getRegionOfInfluence() const { return m_dpvsRegionOfInfluence; }

private:
    ShadowBlobObject();
    ShadowBlobObject(const ShadowBlobObject &);
    ShadowBlobObject &operator=(const ShadowBlobObject &);

    float                    m_radius;                 // +0xa0
    DPVS::RegionOfInfluence *m_dpvsRegionOfInfluence;  // +0xa4
};

SWG_ORIGINAL_LAYOUT(sizeof(ShadowBlobObject) == 0xa8, "ShadowBlobObject is Object + radius + region of influence");

#endif
