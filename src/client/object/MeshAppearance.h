// MeshAppearance.h -- the per-object instance of a MeshAppearanceTemplate: a ShaderPrimitiveSet (one drawable per shader primitive of the template), the DPVS
// object that stands for the mesh in the visibility system, the alpha fade-in state and the customization data.
//
#ifndef SWG_CLIENT_OBJECT_MESHAPPEARANCE_H
#define SWG_CLIENT_OBJECT_MESHAPPEARANCE_H

#include "Appearance.h"
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class MeshAppearanceTemplate;
class ShaderPrimitiveSet;
class Texture;
namespace DPVS { class Object; }

class MeshAppearance : public Appearance
{
public:
    static void install();
    static void setIgnoreCollideParameters(bool ignore);
    static void setFadeInEnabled(bool enabled);
    static bool getFadeInEnabled();

    explicit MeshAppearance(const MeshAppearanceTemplate *appearanceTemplate);
    virtual ~MeshAppearance();

    virtual bool isLoaded() const;
    virtual const Sphere *getSphere() const;
    virtual bool collide(const Vector &start_o, const Vector &end_o, const void *collideParameters, void *collisionInfo) const;
    virtual bool implementsCollide() const;
    virtual AxialBox getTangibleExtent() const;
    virtual float alter(float time);
    virtual void setAlpha(bool opaqueEnabled, float opaqueAlpha, bool alphaEnabled, float alphaAlpha);
    virtual void setCustomizationData(CustomizationData *customizationData);
    virtual void addCustomizationVariables(CustomizationData &customizationData) const;
    virtual void addToWorld();
    virtual void removeFromWorld();
    virtual void render() const;
    virtual void setTexture(uint32_t tag, const Texture &texture);
    virtual void renderShadowBlob(const Vector &position_o, float radius) const;

    const MeshAppearanceTemplate *getMeshAppearanceTemplate() const;
    const ShaderPrimitiveSet *getShaderPrimitiveSet() const { return m_shaderPrimitiveSet; }
    ShaderPrimitiveSet *getShaderPrimitiveSet() { return m_shaderPrimitiveSet; }
    float getOpaqueAlpha() const { return m_opaqueAlpha; }
    float getAlphaAlpha() const { return m_alphaAlpha; }
    bool  isOpaqueEnabled() const { return m_opaqueEnabled; }
    bool  isAlphaEnabled() const { return m_alphaEnabled; }

    // creates the primitive set from the (now available) template data
    void initializeShaderPrimitiveSet();

protected:
    virtual DPVS::Object *getDpvsObject() const;

private:
    MeshAppearance();
    MeshAppearance(const MeshAppearance &);
    MeshAppearance &operator=(const MeshAppearance &);

    ShaderPrimitiveSet *m_shaderPrimitiveSet;      // +0x54
    DPVS::Object       *m_dpvsObject;              // +0x58
    bool                m_textureSetPending;       // +0x5c
    bool                m_opaqueEnabled;           // +0x5d
    bool                m_alphaEnabled;            // +0x5e
    uint32_t            m_textureTag;              // +0x60
    const Texture      *m_texture;                 // +0x64
    float               m_opaqueAlpha;             // +0x68
    float               m_alphaAlpha;              // +0x6c
    CustomizationData  *m_customizationData;       // +0x70
    bool                m_shadowBlobRendered;      // +0x74
};

SWG_ORIGINAL_LAYOUT(sizeof(MeshAppearance) == 0x78, "MeshAppearance is 0x78 bytes (allocation size)");

#endif
