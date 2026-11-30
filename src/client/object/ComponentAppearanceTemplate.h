// ComponentAppearanceTemplate.h -- a composite of several appearance templates, each placed by a transform (.cmp, IFF form 'CMPA'); used for buildings and
// large objects made of separate meshes.
//
#ifndef SWG_CLIENT_OBJECT_COMPONENTAPPEARANCETEMPLATE_H
#define SWG_CLIENT_OBJECT_COMPONENTAPPEARANCETEMPLATE_H

#include "AppearanceTemplate.h"
#include "Transform.h"

#include <vector>
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class IndexedTriangleList;
class Iff;
namespace DPVS { class Model; }

class ComponentAppearanceTemplate : public AppearanceTemplate
{
public:
    struct Part
    {
        const AppearanceTemplate *appearanceTemplate;   // +0
        Transform                 transform;            // +4
    };

    static void install();
    static void remove();
    static AppearanceTemplate *create(const char *name, Iff *iff);

    ComponentAppearanceTemplate(const char *name, Iff *iff);
    virtual ~ComponentAppearanceTemplate();

    virtual Appearance *createAppearance() const;
    virtual void preloadAssets() const;

    int   getNumberOfParts() const;
    const Part &getPart(int index) const;
    const AppearanceTemplate *getPartAppearanceTemplate(int index) const;
    const Transform &getPartTransform(int index) const;
    const IndexedTriangleList *getRadarShape() const { return m_radarShape; }
    DPVS::Model *getTestModel() const;
    void  setTestModel(DPVS::Model *model) const;

private:
    ComponentAppearanceTemplate();
    ComponentAppearanceTemplate(const ComponentAppearanceTemplate &);
    ComponentAppearanceTemplate &operator=(const ComponentAppearanceTemplate &);

    void load(Iff &iff);
    void load_0001(Iff &iff);
    void load_0002(Iff &iff);
    void load_0003(Iff &iff);
    void load_0004(Iff &iff);
    void load_0005(Iff &iff);
    void loadParts(Iff &iff);                                                  // PART: name, transform
    void loadParts_0001(Iff &iff);                                             // PART: name, position, yaw / pitch / roll
    void loadRadar(Iff &iff);
    void loadTestModel();

    std::vector<Part>  *m_parts;        // +0x20
    mutable DPVS::Model *m_testModel;   // +0x24
    IndexedTriangleList *m_radarShape;  // +0x28
};

SWG_ORIGINAL_LAYOUT(sizeof(ComponentAppearanceTemplate::Part) == 0x34, "Part is 0x34 bytes");
SWG_ORIGINAL_LAYOUT(sizeof(ComponentAppearanceTemplate) == 0x2c, "ComponentAppearanceTemplate is 0x2c bytes (allocation size)");

#endif
