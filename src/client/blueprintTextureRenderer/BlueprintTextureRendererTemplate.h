// BlueprintTextureRendererTemplate.h -- the shared description of a .trt blueprint ('BTRT' form): shader templates, textures, vertex / index buffers, one camera
// setup, the render commands that draw the texture and the prepare commands that bind customization values into the shaders before drawing.
//
#ifndef SWG_CLIENT_BLUEPRINTTEXTURERENDERER_BLUEPRINTTEXTURERENDERERTEMPLATE_H
#define SWG_CLIENT_BLUEPRINTTEXTURERENDERER_BLUEPRINTTEXTURERENDERERTEMPLATE_H

#include "LessPointerComparator.h"
#include "TextureRendererTemplate.h"

#include <map>
#include <string>
#include <vector>
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class BlueprintSharedTextureRenderer;
class Camera;
class CustomizationData;
class CustomizationVariable;
class Iff;
class Shader;
class ShaderTemplate;
class StaticIndexBuffer;
class StaticVertexBuffer;
class Texture;
class TextureRenderer;

class BlueprintTextureRendererTemplate : public TextureRendererTemplate
{
public:
    typedef std::vector<int>                    IntVector;
    typedef std::vector<const ShaderTemplate *> ShaderTemplateContainer;
    typedef std::vector<Shader *>               ShaderVector;

    // declared public solely so the hidden implementation classes can derive from them (as in the original)
    class CameraSetup;
    class PrepareCommand;
    class RenderCommand;

    static void install();
    static void remove();
    static bool isInstalled();

    virtual TextureRenderer       *createTextureRenderer() const;
    virtual void                   addCustomizationVariables(CustomizationData &customizationData) const;
    virtual int                    getCustomizationVariableCount() const;
    virtual const std::string     &getCustomizationVariableName(int index) const;
    virtual bool                   isCustomizationVariablePrivate(int index) const;
    virtual CustomizationVariable *createCustomizationVariable(int index) const;

    const StaticVertexBuffer      &getVertexBuffer(int index) const;
    const StaticIndexBuffer       &getIndexBuffer(int index) const;
    const ShaderTemplateContainer &getShaderTemplates() const { return *m_shaderTemplates; }    // inline (+0x24)

    int                            getTextureCount() const { return static_cast<int>(m_textures->size()); }   // inline
    const Texture                 *fetchTexture(int index) const;

    void                           prepareShaders(const IntVector &intValues, ShaderVector &shaders) const;
    bool                           render(Texture *destinationTexture, const IntVector &intValues, ShaderVector &shaders) const;

    // internal use functions (called by the operation loaders)
    int                            submitRangedIntVariable(const std::string &variableName, int minValueInclusive, int maxValueExclusive, bool variableIsPrivate = true);
    int                            submitPaletteColorVariable(const std::string &variableName, const char *palettePathName, bool variableIsPrivate = true);

    const BlueprintSharedTextureRenderer *fetchSharedTextureRenderer(const IntVector &intValues) const;
    void                                  notifySharedTextureDestruction(const BlueprintSharedTextureRenderer *sharedTextureRenderer) const;

    // ---- reconstruction helpers (tests): a canonical text description of the loaded structure, and cheap counters ----------------------------------
    void                           describe(std::vector<std::string> &lines) const;
    size_t                         getSharedTextureRendererCount() const { return m_sharedTextureRendererMap->size(); }
    int                            getPrepareCommandCount() const { return static_cast<int>(m_prepareCommands->size()); }
    int                            getRenderCommandCount() const { return static_cast<int>(m_renderCommands->size()); }
    int                            getVertexBufferCount() const { return static_cast<int>(m_vertexBuffers->size()); }
    int                            getIndexBufferCount() const { return static_cast<int>(m_indexBuffers->size()); }
    const std::string             &getTextureName(int index) const { return (*m_textureNames)[static_cast<size_t>(index)]; }

private:
    class VariableFactory;
    class BasicRangedIntVariableFactory;
    class PaletteColorVariableFactory;

    typedef std::vector<StaticIndexBuffer *>    IndexBufferContainer;
    typedef std::vector<PrepareCommand *>       PrepareCommandContainer;
    typedef std::vector<RenderCommand *>        RenderCommandContainer;
    typedef std::vector<std::string>            StringContainer;
    typedef std::vector<const Texture *>        TextureContainer;
    typedef std::vector<VariableFactory *>      VariableFactoryVector;
    typedef std::vector<StaticVertexBuffer *>   VertexBufferContainer;
    typedef std::map<const IntVector *, BlueprintSharedTextureRenderer *, LessPointerComparator> SharedTextureRendererMap;

    static TextureRendererTemplate *create(Iff *iff, const char *name);

    BlueprintTextureRendererTemplate(Iff *iff, const char *name);
    virtual ~BlueprintTextureRendererTemplate();

    void load_0001(Iff *iff);
    void load_0002(Iff *iff);
    bool findVariableFactory(const std::string &variableName, bool variableIsPrivate, VariableFactory *&variableFactory, int &factoryIndex);

    BlueprintTextureRendererTemplate();
    BlueprintTextureRendererTemplate(const BlueprintTextureRendererTemplate &);
    BlueprintTextureRendererTemplate &operator=(const BlueprintTextureRendererTemplate &);

    CameraSetup                      *m_cameraSetup;              // +0x18
    PrepareCommandContainer          *m_prepareCommands;          // +0x1c
    RenderCommandContainer           *m_renderCommands;           // +0x20
    ShaderTemplateContainer          *m_shaderTemplates;          // +0x24
    StringContainer                  *m_textureNames;             // +0x28
    TextureContainer                 *m_textures;                 // +0x2c
    VertexBufferContainer            *m_vertexBuffers;            // +0x30
    IndexBufferContainer             *m_indexBuffers;             // +0x34
    VariableFactoryVector            *m_variableFactories;        // +0x38
    mutable SharedTextureRendererMap *m_sharedTextureRendererMap; // +0x3c
};

SWG_ORIGINAL_LAYOUT(sizeof(BlueprintTextureRendererTemplate) == 0x40, "BlueprintTextureRendererTemplate is 0x40 bytes (operator new 0x40)");

#endif
