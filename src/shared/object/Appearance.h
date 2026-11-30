// Appearance.h -- the renderable/collidable "look" of an Object; derived classes (NoRenderAppearance here, the client appearances elsewhere) override
// the virtuals.
//
#ifndef SWG_SHARED_OBJECT_APPEARANCE_H
#define SWG_SHARED_OBJECT_APPEARANCE_H

#include "AxialBox.h"
#include "Transform.h"
#include "Vector.h"

#include <cstdint>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class AppearanceTemplate;
class CrcString;
class CustomizationData;
class Extent;
class Hardpoint;
class Object;
class Sphere;
class Texture;
class IndexedTriangleList;
namespace DPVS { class Object; }

class Appearance
{
public:
    typedef void (*RenderHardpointFunction)(const Transform &transform_h2w, bool renderName, const char *name);

    static void install();
    static void beginNewFrame();
    static void setRenderHardpointFunction(RenderHardpointFunction function);
    static bool canRenderEffects();
    static void enableRenderEffects(bool enable);
    static int  getFrameNumber();

    void useRenderEffectsFlag(bool yesno);
    bool usesRenderEffectsFlag() const;

public:
    explicit Appearance(const AppearanceTemplate *newAppearanceTemplate);
    virtual ~Appearance();                                                   // slot 0

    const AppearanceTemplate *getAppearanceTemplate() const { return m_appearanceTemplate; }
    const char *getAppearanceTemplateName() const;
    const char *getFloorName() const;

    virtual bool isLoaded() const;                                           // slot 1
    virtual const Sphere *getSphere() const;                                 // slot 2
    virtual bool collide(const Vector &start_o, const Vector &end_o, const void *collideParameters, void *collisionInfo) const; // slot 3
    virtual bool implementsCollide() const;                                  // slot 4
    virtual const Extent *getExtent() const;                                 // slot 5
    virtual void setExtent(const Extent *newExtent);                         // slot 6
    virtual AxialBox getTangibleExtent() const;                              // slot 7
    virtual float alter(float time);                                         // slot 8
    virtual void setAlpha(bool opaqueEnabled, float opaqueAlpha, bool alphaEnabled, float alphaAlpha); // slot 9
    virtual void setOwner(Object *newOwner);                                 // slot 10
    virtual void setCustomizationData(CustomizationData *customizationData); // slot 11
    virtual void addCustomizationVariables(CustomizationData &customizationData) const; // slot 12
    virtual void setKeepAlive(bool keepAlive);                               // slot 13
    virtual bool findHardpoint(const CrcString &hardpointName, Transform &hardpointTransform) const; // slot 14
    virtual int getHardpointCount() const;                                   // slot 15
    virtual int getHardpointIndex(const CrcString &hardpointName, bool optional = false) const; // slot 16
    virtual const Hardpoint &getHardpoint(int index) const;                  // slot 17
    virtual void setScale(const Vector &scale);                              // slot 18
    virtual const Vector &getScale() const;                                  // slot 19
    virtual void addToWorld();                                               // slot 20
    virtual void removeFromWorld();                                          // slot 21
    virtual void preRender() const;                                          // slot 22
    virtual void render() const;                                             // slot 23
    virtual void objectListCameraRender() const;                             // slot 24
    virtual void setTexture(uint32_t tag, const Texture &texture);           // slot 25
    virtual void setShadowBlobAllowed();                                     // slot 26
    virtual void renderShadowBlob(const Vector &position_o, float radius) const; // slot 27
    virtual const IndexedTriangleList *getRadarShape() const;                // slot 28
    virtual void *asSkeletalAppearance2();                                   // slots 29..40
    virtual const void *asSkeletalAppearance2() const;
    virtual void *asComponentAppearance();
    virtual const void *asComponentAppearance() const;
    virtual void *asDetailAppearance();
    virtual const void *asDetailAppearance() const;
    virtual void *asParticleEffectAppearance();
    virtual const void *asParticleEffectAppearance() const;
    virtual void *asSwooshAppearance();
    virtual const void *asSwooshAppearance() const;
    virtual void *asLightningAppearance();
    virtual const void *asLightningAppearance() const;
    virtual void onEvent(uint32_t eventId);                                  // slot 41

    Object *getOwner() { return m_owner; }
    const Object *getOwner() const { return m_owner; }

    void setTransform_w(const Transform &t) const;
    const Transform &getTransform_w() const { return m_appearanceToWorld; }

    bool isAlive() const;
    bool getShadowBlobAllowed() const;
    void setRenderedThisFrame() const;
    bool getRenderedThisFrame() const;
    bool getRenderedLastFrame() const;
    int  getRenderedFrameNumber() const { return m_renderedFrameNumber; }
    void setUniformScale(float scale) { setScale(Vector(scale, scale, scale)); }
    float getUniformScale() const { return getScale().x; }

protected:
    void extentChanged() const;
    virtual bool realIsAlive() const;                                        // slot 42
    virtual void onScaleModified(const Vector &oldScale, const Vector &newScale); // slot 43
    virtual DPVS::Object *getDpvsObject() const;                             // slot 44

private:
    Appearance();
    Appearance(const Appearance &);
    Appearance &operator=(const Appearance &);

    const AppearanceTemplate *m_appearanceTemplate;   // +4
protected:
    const Extent *m_extent;                           // +8
private:
    Object *m_owner;                                  // +0xc
    mutable int m_renderedFrameNumber;                // +0x10
    Vector m_scale;                                   // +0x14
    bool m_keepAlive;                                 // +0x20
    bool m_useRenderEffectsFlag;                      // +0x21
    bool m_shadowBlobAllowed;                         // +0x22
    mutable Transform m_appearanceToWorld;            // +0x24
};

SWG_ORIGINAL_LAYOUT(sizeof(Appearance) == 0x54, "Appearance is 0x54 bytes (allocation size)");

#endif
