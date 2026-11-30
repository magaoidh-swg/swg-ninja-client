// ShaderTemplate.h -- shader templates (.sht: SSHT, CSHD, SWSH, SWTS, OPST) and effects (.eft: EFCT/IMPL/PASS/STAG/PFFP/PPSH).
#ifndef SWG_APPEARANCE_SHADERTEMPLATE_H
#define SWG_APPEARANCE_SHADERTEMPLATE_H

#include "AppearanceCommon.h"

namespace swg_empirical {

struct ShaderTemplate;
struct ShaderEffect;

// ShaderTemplateList::fetch(iff): either a NAME chunk (shader file path) or an inline shader template FORM
struct ShaderTemplateRef
{
    std::string name;                                  // set when the NAME form was used
    std::shared_ptr<ShaderTemplate> inlineTemplate;    // set when an inline FORM SSHT/CSHD/SWSH/SWTS/OPST was used
    bool isInline() const { return inlineTemplate != nullptr; }
    static ShaderTemplateRef load(Iff &iff);
};

// ShaderEffectList::fetch(iff): NAME chunk (.eft path) or inline FORM EFCT
struct ShaderEffectRef
{
    std::string name;
    std::shared_ptr<ShaderEffect> inlineEffect;
    bool isInline() const { return inlineEffect != nullptr; }
    static ShaderEffectRef load(Iff &iff);
};

// ----------------------------------------------------------------------------------------------- effects

struct ShaderImplementationPassFixedFunctionPipeline
{
    int  version = 1;                 // 0 = old inline-in-DATA record (only inside PASS 0000/0002), 1 = PFFP 0001 chunk
    bool lighting = false, lightingSpecularEnable = false, lightingColorVertex = false;
    Tag  deprecatedLightingMaterialTag = 0;               // PFFP 0000 / old inline only
    uint8_t ambientSource = 0, diffuseSource = 0, specularSource = 0, emissiveSource = 0;   // MaterialSource
};

struct ShaderImplementationPassStage
{
    int version = 0;
    uint8_t colorOperation = 0;
    struct Arg
    {
        uint8_t argument = 0;
        bool complement = false;
        bool alphaReplicate = false;
    };
    Arg colorArg[3];
    uint8_t alphaOperation = 0;
    Arg alphaArg[3];                  // alphaReplicate unused
    uint8_t resultArgument = 0;
    Tag textureTag = 0, textureCoordinateSetTag = 0;
    uint8_t addressU = 0, addressV = 0, addressW = 0, mipFilter = 0, minFilter = 0, magFilter = 0;   // 0000 only
    uint8_t coordinateGeneration = 0;
};

struct ShaderImplementationPassPixelShader
{
    struct TextureSampler
    {
        int textureIndex = 0;
        Tag textureTag = 0;
        int version = 2;
    };
    std::string programName;          // pixel_program/*.psh
    std::vector<TextureSampler> samplers;
};

struct ShaderImplementationPass
{
    int  version = 0;
    int  declaredStages = 0;
    uint8_t shadeMode = 0, fogMode = 0;
    bool ditherEnable = false, heat = false;
    bool zEnable = true, zWrite = true;
    uint8_t zCompare = 0;
    bool alphaBlendEnable = false;
    uint8_t alphaBlendOperation = 0, alphaBlendSource = 0, alphaBlendDestination = 0;
    bool alphaTestEnable = false;
    Tag alphaTestReferenceValueTag = 0;
    uint8_t alphaTestFunction = 0;
    uint8_t writeEnable = 0;
    Tag textureFactorTag = 0, textureFactorTag2 = 0, textureScrollTag = 0;
    bool stencilEnable = false, stencilTwoSidedMode = false;
    Tag stencilReferenceValueTag = 0;
    uint8_t stencilCompareFunction = 0, stencilPassOperation = 0, stencilZFailOperation = 0, stencilFailOperation = 0;
    uint8_t stencilCcwCompareFunction = 0, stencilCcwPassOperation = 0, stencilCcwZFailOperation = 0, stencilCcwFailOperation = 0;
    uint32_t stencilWriteMask = 0, stencilMask = 0;
    Tag materialTag = 0;
    bool hasFixedFunctionPipeline = false;
    ShaderImplementationPassFixedFunctionPipeline fixedFunctionPipeline;
    std::string vertexShaderName;     // vertex_program/*.vsh (FORM PVSH), empty if the fixed function pipeline is used
    bool hasPixelShader = false;
    ShaderImplementationPassPixelShader pixelShader;
    std::vector<ShaderImplementationPassStage> stages;
    static ShaderImplementationPass load(Iff &iff);     // enters FORM PASS
};

struct ShaderImplementation
{
    int version = 0;
    std::vector<int32_t> shaderCapabilities;   // SCAP (v4+): (major<<8)|minor style words, e.g. 0x205 = 2.5 [H]
    std::vector<Tag>     optionTags;           // OPTN (v3+), e.g. DOT3, HIQL, NHOL
    Tag    phase = 0;                          // MAIN, ALPH, ... (0 for IMPL 0000)
    bool   castsShadows = false, isCollidable = false;
    bool   hasCastsCollidable = false;         // v5+ only
    std::vector<ShaderImplementationPass> passes;
    static ShaderImplementation load(Iff &iff); // enters FORM IMPL
};

struct ShaderEffect
{
    int  version = 0;
    bool containsPrecalculatedVertexLighting = false;   // EFCT 0001
    std::vector<ShaderImplementation> implementations;
    static ShaderEffect load(Iff &iff);         // enters FORM EFCT
};

// ----------------------------------------------------------------------------------------------- shader templates

struct ShaderMaterial        // MATL: 4 ARGB colour vectors (a,r,g,b floats) + specular power
{
    Tag   tag = 0;
    float ambient[4] = {0}, diffuse[4] = {0}, emissive[4] = {0}, specular[4] = {0};
    float specularPower = 0;
};

struct ShaderTextureData     // TXM
{
    int  version = 0;
    Tag  tag = 0;
    bool placeholder = false;
    uint8_t addressU = 0, addressV = 0, addressW = 0, mipFilter = 0, minFilter = 0, magFilter = 0, maxAnisotropy = 1;
    std::string name;         // NAME chunk (empty for placeholders)
};

struct SwitcherData          // FORM DTST/DFST/DRFS/DRTS/DPPT/DRFT (sharedSwitcher templates)
{
    Tag     type = 0;
    int32_t numberOfStates = 0;
    std::vector<float> times; // 0..2 floats depending on the type
};

struct ShaderTemplate
{
    enum Kind { K_static, K_customizable, K_switch, K_textureSwitch, K_optional };
    Kind kind = K_static;
    Tag  rootTag = 0;         // SSHT / CSHD / SWSH / SWTS / OPST
    int  version = 0;

    // SSHT
    ShaderEffectRef effect;
    std::vector<ShaderMaterial>    materials;
    std::vector<ShaderTextureData> textures;
    std::vector<std::pair<Tag, uint8_t>>  textureCoordinateSets;   // TCSS
    std::vector<std::pair<Tag, uint32_t>> textureFactors;          // TFNS
    std::vector<std::pair<Tag, std::vector<float>>> textureScrolls;// TSNS (u1,v1,u2,v2)
    std::vector<std::pair<Tag, uint8_t>>  alphaReferenceValues;    // ARVS
    std::vector<std::pair<Tag, uint32_t>> stencilReferenceValues;  // SRVS

    // CSHD (base in `base`), SWTS (base in `base`, textures in `switchTextures`), SWSH (children)
    ShaderTemplateRef base;
    struct CustomizationVariable
    {
        std::string op;
        std::string name;
        bool isPrivate = true;
        std::string palette;
        int32_t defaultIndex = 0;
        Tag tag = 0;
    };
    std::vector<CustomizationVariable> variables;        // MATR AMCL/DFCL/EMCL (tag = material) + TFAC PAL (tag = texture factor)
    std::vector<std::string> customTextures;             // TXTR DATA
    struct TextureOperation
    {
        Tag tag = 0;
        int16_t baseIndex = 0, count = 0;
        std::string variableName;
        bool isPrivate = false;
        int16_t defaultIndex = 0;
    };
    std::vector<TextureOperation> textureOperations;     // TXTR CUST TX1D
    SwitcherData switcher;                               // SWSH, SWTS
    std::vector<ShaderTemplateRef> children;             // SWSH
    std::vector<std::pair<Tag, std::string>> switchTextures;   // SWTS TEXT {tag, path}
    std::string optionalText;                            // OPST INFO string

    // Parses the shader template FORM at the current position (any root tag).
    static std::shared_ptr<ShaderTemplate> load(Iff &iff);
    // Parses a standalone .sht file image.
    static std::shared_ptr<ShaderTemplate> loadFile(const std::vector<uint8_t> &bytes);

    // path references (normalized: '/' separators, lower case) found anywhere inside (including inline templates/effects)
    void collectReferences(std::vector<std::string> &textures, std::vector<std::string> &shaders, std::vector<std::string> &effects) const;
};

ShaderEffect loadEffectFile(const std::vector<uint8_t> &bytes);   // standalone .eft

} // namespace swg_empirical

#endif
