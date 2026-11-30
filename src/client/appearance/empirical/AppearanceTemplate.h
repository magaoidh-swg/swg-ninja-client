// AppearanceTemplate.h -- APPR base (extents, collision extent, hardpoints, floor name) + APT redirector.
#ifndef SWG_APPEARANCE_APPEARANCETEMPLATE_H
#define SWG_APPEARANCE_APPEARANCETEMPLATE_H

#include "AppearanceCommon.h"

namespace swg_empirical {

// sharedCollision Extent hierarchy as stored on disk: FORM <extent tag> > FORM <ver> > ...
class Extent
{
public:
    enum Kind { K_null, K_sphere, K_box, K_cylinder, K_orientedCylinder, K_component, K_detail, K_mesh };
    Kind kind = K_null;
    int  version = 0;                    // version of the extent form (EXBX 0000/0001, EXSP 0000/0001, ...)
    Sphere  sphere;                      // EXSP, EXBX (bounding sphere)
    AxialBox box;                        // EXBX: stored max,min on disk; kept as min/max
    float   cylinder[8] = {0};           // XCYL: base xyz, radius, height; XOCL: base xyz, axis xyz, radius, height
    std::vector<Extent> children;        // CMPT / DTAL: contents of FORM CPST (bounding EXSP first, then parts)
    IndexedTriangleList mesh;            // CMSH
    bool isNull() const { return kind == K_null; }

    // ExtentList::create: reads the next child, which must be a FORM NULL / EXSP / EXBX / XCYL / XOCL / CMPT / DTAL / CMSH.
    static Extent load(Iff &iff);
};

struct Hardpoint
{
    std::string name;
    Transform   transform;
};

// AppearanceTemplate::load (FORM APPR > FORM 0003 > extent, collision extent, [HPTS], FLOR)
struct AppearanceTemplateBase
{
    int  version = 0;
    Extent extent;                       // visual extent (EXBX in all files except 150 DTLA v5 files that have NULL)
    Extent collisionExtent;
    std::vector<Hardpoint> hardpoints;
    bool hasFloor = false;
    std::string floorName;

    static AppearanceTemplateBase load(Iff &iff);               // enters FORM APPR
    static Extent loadExtents(Iff &iff) { return Extent::load(iff); }
    static std::vector<Hardpoint> loadHardpoints(Iff &iff);     // optional FORM HPTS
};

// .apt appearance redirector: FORM APT  > FORM 0000 > NAME
struct AppearanceRedirector
{
    std::string targetName;
    bool nameHadNoTerminator = false;
    static AppearanceRedirector load(Iff &iff);
};

} // namespace swg_empirical

#endif
