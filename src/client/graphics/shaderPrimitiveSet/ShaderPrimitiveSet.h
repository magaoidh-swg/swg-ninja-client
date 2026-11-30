// ShaderPrimitiveSet.h -- the per-appearance instance of a ShaderPrimitiveSetTemplate: one LocalShaderPrimitive (a ShaderPrimitive the sorter can
// draw) per template primitive, each with its own fetched (or customised, modifiable) Shader.
//
#ifndef SWG_CLIENT_GRAPHICS_SHADERPRIMITIVESET_SHADERPRIMITIVESET_H
#define SWG_CLIENT_GRAPHICS_SHADERPRIMITIVESET_SHADERPRIMITIVESET_H

#include "ShaderPrimitiveSetTemplate.h"
#include "clientGraphics/ShaderPrimitive.h"

#include <vector>

class Appearance;
class CustomizationData;
class Shader;
class StaticIndexBuffer;
class StaticVertexBuffer;
class Texture;

class ShaderPrimitiveSet
{
public:
    class LocalShaderPrimitive : public ShaderPrimitive
    {
    public:
        static void install();                                                      // MemoryBlockManager "ShaderPrimitiveSet::LocalShaderPrimitive::mbm"
        static void remove();
        static void *operator new(size_t size);
        static void  operator delete(void *pointer);

        LocalShaderPrimitive(const Appearance *appearance, const ShaderPrimitiveSet *shaderPrimitiveSet,
                             const ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate *localShaderPrimitiveTemplate);
        virtual ~LocalShaderPrimitive();

        virtual void                getCostEstimate(int &numberOfVertices, int &numberOfTriangles, float &complexity) const;
        virtual float               alter(float time);
        virtual const StaticShader &prepareToView() const;
        virtual const Vector        getPosition_w() const;
        virtual float               getDepthSquaredSortKey() const;
        virtual int                 getVertexBufferSortKey() const;
        virtual void                prepareToDraw() const;
        virtual void                draw() const;
        virtual void                setCustomizationData(CustomizationData *customizationData);
        virtual void                addCustomizationVariables(CustomizationData &customizationData) const;

        const Shader *getShader() const { return m_shader; }
        const ShaderTemplate *getShaderTemplate() const;
        const ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate *getLocalShaderPrimitiveTemplate() const { return m_template; }
        void setTexture(uint32_t tag, const Texture &texture);
        bool collide(const Vector &start, const Vector &end, const CollideParameters &collideParameters, CollisionInfo &result) const;

    private:
        LocalShaderPrimitive(const LocalShaderPrimitive &);
        LocalShaderPrimitive &operator=(const LocalShaderPrimitive &);
        void makeShaderModifiable();                                                // the "if (m_modifiableShader == NULL) convertToModifiableShader" part of slot 9 / setTexture

        const Appearance                                                *m_appearance;       // +4
        const ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate  *m_template;         // +8
        const Shader                                                    *m_shader;           // +0xc
        Shader                                                          *m_modifiableShader; // +0x10
        const ShaderPrimitiveSet                                        *m_shaderPrimitiveSet; // +0x14
    };

    ShaderPrimitiveSet(const Appearance *appearance, const ShaderPrimitiveSetTemplate *shaderPrimitiveSetTemplate);
    ~ShaderPrimitiveSet();

    float alter(float time);                                                        // minimum of the primitives' alter results
    void  render() const;                                                           // ShaderPrimitiveSorter::add for every primitive
    void  renderWithAlphaFadeOpacity(bool opaqueEnabled, float opaqueAlpha, bool alphaEnabled, float alphaAlpha) const;
    void  setCustomizationData(CustomizationData *customizationData);
    void  addCustomizationVariables(CustomizationData &customizationData) const;
    int   getNumberOfLocalShaderPrimitives() const;
    const Shader *getShader(int index) const;
    const ShaderTemplate *getShaderTemplate(int index) const;
    const StaticVertexBuffer *getVertexBuffer(int index) const;
    const StaticIndexBuffer *getIndexBuffer(int index) const;
    LocalShaderPrimitive *getLocalShaderPrimitive(int index) const;
    void  getCostEstimate(int &numberOfVertices, int &numberOfTriangles, float &complexity) const;
    void  setTexture(uint32_t tag, const Texture &texture);
    bool  collide(const Vector &start, const Vector &end, const CollideParameters &collideParameters, CollisionInfo &result) const;

private:
    ShaderPrimitiveSet(const ShaderPrimitiveSet &);
    ShaderPrimitiveSet &operator=(const ShaderPrimitiveSet &);

    std::vector<LocalShaderPrimitive *> *m_localShaderPrimitives;   // +0
    int m_reserved[3];                                              // +4..+0xc (written 0, never read in the image)
};

#endif
