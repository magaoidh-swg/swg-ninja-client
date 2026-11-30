// ShaderPrimitive (vtable, 19 slots, sizeof 4)
// ShaderPrimitive.h
//
#ifndef SWG_CLIENT_GRAPHICS_CORE_SHADERPRIMITIVE_H
#define SWG_CLIENT_GRAPHICS_CORE_SHADERPRIMITIVE_H

#include "Vector.h"
#include "../../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class CollisionInfo;
class CustomizationData;
class SoftwareBlendSkeletalShaderPrimitive;
class StaticShader;
class TextureRendererShaderPrimitive;

class ShaderPrimitive
{
public:
    enum SkinningMode
    {
        SM_noSkinning,
        SM_hardSkinning,
        SM_softSkinning
    };

public:
    ShaderPrimitive();
    virtual ~ShaderPrimitive();

    virtual void                getCostEstimate(int &numberOfVertices, int &numberOfTriangles, float &complexity) const;
    virtual float               alter(float time);
    virtual const StaticShader &prepareToView() const = 0;                                      // slot 3
    virtual const Vector        getPosition_w() const = 0;                                      // slot 4
    virtual float               getDepthSquaredSortKey() const = 0;                             // slot 5
    virtual int                 getVertexBufferSortKey() const = 0;                             // slot 6
    virtual void                prepareToDraw() const = 0;                                      // slot 7
    virtual void                draw() const = 0;                                               // slot 8
    virtual void                setCustomizationData(CustomizationData *customizationData);
    virtual void                addCustomizationVariables(CustomizationData &customizationData) const;
    virtual void                calculateSkinnedGeometryNow();
    virtual void                setSkinningMode(SkinningMode skinningMode);
    virtual bool                isReady() const;
    virtual bool                collide(const Vector &start_o, const Vector &end_o, CollisionInfo &result) const;

    virtual SoftwareBlendSkeletalShaderPrimitive       *asSoftwareBlendSkeletalShaderPrimitive();          // slot 16 (non-const)
    virtual SoftwareBlendSkeletalShaderPrimitive const *asSoftwareBlendSkeletalShaderPrimitive() const;   // slot 15 (const)
    virtual TextureRendererShaderPrimitive             *asTextureRendererShaderPrimitive();               // slot 18 (non-const)
    virtual TextureRendererShaderPrimitive const       *asTextureRendererShaderPrimitive() const;         // slot 17 (const)

private:
    ShaderPrimitive(const ShaderPrimitive &);
    ShaderPrimitive &operator=(const ShaderPrimitive &);
};

SWG_ORIGINAL_LAYOUT(sizeof(ShaderPrimitive) == 4, "ShaderPrimitive is just the vptr (stores only [this])");

#endif
