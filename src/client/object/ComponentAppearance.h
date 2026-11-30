// ComponentAppearance.h -- the instance of a ComponentAppearanceTemplate: one child Object per part, each carrying the part's appearance, kept in an ObjectList and
// positioned by the template's part transforms.
//
#ifndef SWG_CLIENT_OBJECT_COMPONENTAPPEARANCE_H
#define SWG_CLIENT_OBJECT_COMPONENTAPPEARANCE_H

#include "Appearance.h"
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class BoxExtent;
class ComponentAppearanceTemplate;
class ObjectList;
namespace DPVS { class Model; class Object; }

class ComponentAppearance : public Appearance
{
public:
    explicit ComponentAppearance(const ComponentAppearanceTemplate *appearanceTemplate);
    virtual ~ComponentAppearance();

    virtual bool isLoaded() const;
    virtual bool collide(const Vector &start_o, const Vector &end_o, const void *collideParameters, void *collisionInfo) const;
    virtual bool implementsCollide() const;
    virtual const Extent *getExtent() const;
    virtual AxialBox getTangibleExtent() const;
    virtual float alter(float time);
    virtual void setAlpha(bool opaqueEnabled, float opaqueAlpha, bool alphaEnabled, float alphaAlpha);
    virtual void setOwner(Object *newOwner);
    virtual void addToWorld();
    virtual void removeFromWorld();
    virtual void objectListCameraRender() const;
    virtual void setTexture(uint32_t tag, const Texture &texture);
    virtual void setShadowBlobAllowed();
    virtual const IndexedTriangleList *getRadarShape() const;
    virtual void *asComponentAppearance();
    virtual const void *asComponentAppearance() const;

    const ComponentAppearanceTemplate *getComponentAppearanceTemplate() const;
    ObjectList *getObjectList() const { return m_objectList; }
    bool isExtentPending() const { return m_extentPending; }

    BoxExtent *createExtent();                                         // NULL until every part is loaded

protected:
    virtual DPVS::Object *getDpvsObject() const;

private:
    ComponentAppearance();
    ComponentAppearance(const ComponentAppearance &);
    ComponentAppearance &operator=(const ComponentAppearance &);

    void updateTestModel();
    DPVS::Model *createTestModel(const ComponentAppearanceTemplate *appearanceTemplate);

    bool          m_extentPending;   // +0x54
    DPVS::Object *m_dpvsObject;      // +0x58
    ObjectList   *m_objectList;      // +0x5c
};

SWG_ORIGINAL_LAYOUT(sizeof(ComponentAppearance) == 0x60, "ComponentAppearance is 0x60 bytes (allocation size)");

#endif
