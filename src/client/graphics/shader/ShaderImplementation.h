// ShaderImplementation.h -- the FORM IMPL data of a shader: its render passes, the fixed-function / vertex-shader / pixel-shader pieces of
// a pass, the texture stages and samplers, plus the empty GraphicsData base classes that the Direct3D plugin derives from.
//
//   class                                              object size
//   ShaderImplementation                               0x18
//   ShaderImplementationPass                           0x80   (PASS 0000..0009)
//   ShaderImplementationPassFixedFunctionPipeline      0x18
//   ShaderImplementationPassVertexShader               0x20
//   ShaderImplementationPassStage                      0x60   (STAG 0000/0001)
//   ShaderImplementationPassPixelShader                0x0c   (PPSH 0001)
//   ShaderImplementationPassPixelShaderProgram         0x1c
//   ShaderImplementationPassPixelShaderTextureSampler  0x20   (PTXM 0000/0001/0002)
//
// Limits of this client: IMPL versions 0000..0007 only, PASS versions 0000..0009, no option-tag list that
// survives a load, no heat pass.  A FORM with an unknown version is skipped silently, as the retail exe does (the one call it makes only
// formats a location string); the number of skipped forms is available from unknownVersionCount().
#ifndef SWG_CLIENT_GRAPHICS_SHADER_SHADERIMPLEMENTATION_H
#define SWG_CLIENT_GRAPHICS_SHADER_SHADERIMPLEMENTATION_H

#include "CrcStrings.h"
#include "Tag.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT
#include "../ClientGraphics/EngineObjectLayout.h"      // the fields the graphics plugin reads, per architecture

class Iff;
class StaticShaderTemplate;

// ---------------------------------------------------------------------------------------------------------------------------------
// Graphics data bases: one virtual slot (the destructor); the plugin derives its own data from them.
// Destructors, and.
class ShaderImplementationGraphicsData { public: virtual ~ShaderImplementationGraphicsData(); };
class ShaderImplementationPassVertexShaderGraphicsData { public: virtual ~ShaderImplementationPassVertexShaderGraphicsData(); };
class ShaderImplementationPassPixelShaderProgramGraphicsData { public: virtual ~ShaderImplementationPassPixelShaderProgramGraphicsData(); };

// ---------------------------------------------------------------------------------------------------------------------------------
class ShaderImplementationPassFixedFunctionPipeline
{
public:
    enum MaterialSource
    {
        MS_Material, MS_VertexColor0, MS_VertexColor1
    };

    ShaderImplementationPassFixedFunctionPipeline(Iff &iff, bool legacyLayout);
    ~ShaderImplementationPassFixedFunctionPipeline();

    bool           m_lighting, m_lightingSpecularEnable, m_lightingColorVertex;    // +0, +1, +2
    Tag m_deprecated_lightingMaterialTag;                                          // +4
    MaterialSource m_lightingAmbientColorSource, m_lightingDiffuseColorSource;     // +8, +0xc
    MaterialSource m_lightingSpecularColorSource, m_lightingEmissiveColorSource;   // +0x10, +0x14

private:
    void load(Iff &iff);
    void load_old(Iff &iff);
    void load_0000(Iff &iff);
    void load_0001(Iff &iff);
    ShaderImplementationPassFixedFunctionPipeline(const ShaderImplementationPassFixedFunctionPipeline &) = delete;
    ShaderImplementationPassFixedFunctionPipeline &operator=(const ShaderImplementationPassFixedFunctionPipeline &) = delete;
};

// ---------------------------------------------------------------------------------------------------------------------------------
class ShaderImplementationPassVertexShader
{
public:
    static const ShaderImplementationPassVertexShader *fetch(const char *path);          // creates when missing
    static const ShaderImplementationPassVertexShader *fetchNoCreate(const char *path);  // the asynchronous loader's flavour
    static void reportDangling();                                                        // no original: the retail exe has none
    static int  liveCount();                                                             // test support: vertex shaders still in the registry

    void fetch() const;
    void release() const;
    bool usesTextureCoordinateSet(Tag) const { return true; }                            // always true in the original
    const char *getFilename() const { return m_fileName.getString(); }                  // (not in the retail function list)

    // +0 reference count, +4 file name (0x10 bytes), +0x14 text, +0x18 text length, +0x1c plugin data
    mutable int m_referenceCount;
    PersistentCrcString m_fileName;
    char *m_text;
    int m_textLength;
    ShaderImplementationPassVertexShaderGraphicsData *m_graphicsData;

private:
    explicit ShaderImplementationPassVertexShader(const CrcString &fileName);
    ~ShaderImplementationPassVertexShader();
    void load(const CrcString &fileName);
    static const ShaderImplementationPassVertexShader *fetch(const char *path, bool createIfMissing);
    ShaderImplementationPassVertexShader(const ShaderImplementationPassVertexShader &) = delete;
    ShaderImplementationPassVertexShader &operator=(const ShaderImplementationPassVertexShader &) = delete;
};

// ---------------------------------------------------------------------------------------------------------------------------------
class ShaderImplementationPassStage
{
public:
    enum TextureAddress
    {
        TA_wrap, TA_mirror, TA_clamp, TA_border, TA_mirrorOnce, TA_invalid
    };
    enum TextureFilter
    {
        TF_none, TF_point, TF_linear, TF_anisotropic, TF_flatCubic, TF_gaussianCubic, TF_invalid
    };
    enum CoordinateGeneration
    {
        CG_passThru, CG_cameraSpacePosition, CG_cameraSpaceNormal,
        CG_cameraSpaceReflectionVector, CG_scroll1, CG_scroll2
    };
    enum TextureOperation
    {
        TO_disable, TO_selectArg1, TO_selectArg2, TO_modulate, TO_modulate2x, TO_modulate4x,
        TO_add, TO_addSigned, TO_addSigned2x, TO_subtract, TO_addSmooth,
        TO_blendDiffuseAlpha, TO_blendTextureAlpha, TO_blendFactorAlpha, TO_blendTextureAlphapm, TO_blendCurrentAlpha,
        TO_premodulate, TO_modulateAlpha_addColor, TO_modulateColor_addAlpha, TO_modulateInvalpha_addColor,
        TO_modulateInvcolor_addAlpha, TO_bumpEnvMap, TO_bumpEnvMapLuminance, TO_dotProduct3, TO_multiplyAdd, TO_lerp
    };
    enum TextureArgument
    {
        TA_current, TA_diffuse, TA_specular, TA_temp, TA_texture, TA_textureFactor
    };

    explicit ShaderImplementationPassStage(Iff &iff);
    ~ShaderImplementationPassStage();
    bool usesTexture(Tag t) const { return t == m_textureTag; }
    bool usesTextureCoordinateSet(Tag t) const { return t == m_textureCoordinateSetTag; }

    // color blend: operation, then three (argument, complement, alpha-replicate) triples; alpha blend: operation, then three (argument, complement) pairs
    TextureOperation m_colorOperation;                                                                     // +0
    TextureArgument m_colorArgument0;                                                                      // +4
    bool m_colorArgument0Complement, m_colorArgument0AlphaReplicate;                                       // +8, +9
    TextureArgument m_colorArgument1;                                                                      // +0xc
    bool m_colorArgument1Complement, m_colorArgument1AlphaReplicate;                                       // +0x10, +0x11
    TextureArgument m_colorArgument2;                                                                      // +0x14
    bool m_colorArgument2Complement, m_colorArgument2AlphaReplicate;                                       // +0x18, +0x19
    TextureOperation m_alphaOperation;                                                                     // +0x1c
    TextureArgument m_alphaArgument0;                                                                      // +0x20
    bool m_alphaArgument0Complement;                                                                       // +0x24
    TextureArgument m_alphaArgument1;                                                                      // +0x28
    bool m_alphaArgument1Complement;                                                                       // +0x2c
    TextureArgument m_alphaArgument2;                                                                      // +0x30
    bool m_alphaArgument2Complement;                                                                       // +0x34
    TextureArgument m_resultArgument;                                                                      // +0x38
    Tag m_textureTag, m_textureCoordinateSetTag;                                                           // +0x3c, +0x40
    TextureAddress m_textureAddressU, m_textureAddressV, m_textureAddressW;                                // +0x44, +0x48, +0x4c
    TextureFilter m_textureMipFilter, m_textureMinificationFilter, m_textureMagnificationFilter;           // +0x50, +0x54, +0x58
    CoordinateGeneration m_textureCoordinateGeneration;                                                     // +0x5c

private:
    void load(Iff &iff);
    void load_0000(Iff &iff);
    void load_0001(Iff &iff);
    ShaderImplementationPassStage(const ShaderImplementationPassStage &) = delete;
    ShaderImplementationPassStage &operator=(const ShaderImplementationPassStage &) = delete;
};

// ---------------------------------------------------------------------------------------------------------------------------------
class ShaderImplementationPassPixelShaderTextureSampler
{
public:
    using Stage = ShaderImplementationPassStage;      // the sampler shares the stage's address and filter enums

    explicit ShaderImplementationPassPixelShaderTextureSampler(Iff &iff);
    ~ShaderImplementationPassPixelShaderTextureSampler();
    bool usesTexture(Tag t) const { return t == m_textureTag; }

    int m_textureIndex;                                                      // +0
    Tag m_textureTag;                                                        // +4
    Stage::TextureAddress m_textureAddressU, m_textureAddressV, m_textureAddressW;   // +8, +0xc, +0x10
    Stage::TextureFilter  m_textureMipFilter, m_textureMinificationFilter, m_textureMagnificationFilter;   // +0x14, +0x18, +0x1c

private:
    void load(Iff &iff);
    void load_0000(Iff &iff);
    void load_0001(Iff &iff);
    void load_0002(Iff &iff);
    ShaderImplementationPassPixelShaderTextureSampler(const ShaderImplementationPassPixelShaderTextureSampler &) = delete;
    ShaderImplementationPassPixelShaderTextureSampler &operator=(const ShaderImplementationPassPixelShaderTextureSampler &) = delete;
};

// ---------------------------------------------------------------------------------------------------------------------------------
class ShaderImplementationPassPixelShaderProgram
{
public:
    static const ShaderImplementationPassPixelShaderProgram *fetch(const char *path);          // creates when missing
    static const ShaderImplementationPassPixelShaderProgram *fetchNoCreate(const char *path);
    static int liveCount();

    void fetch() const;
    void release() const;
    const char *getFileName() const { return m_fileName.getString(); }   // DllExport (imported by the plugin)
    int getVersionMajor() const;                                         // (m_exe[0] >> 8) & 0xff
    int getVersionMinor() const;                                         // m_exe[0] & 0xff

    // +0 reference count, +4 file name, +0x14 the compiled token stream (chunk PEXE), +0x18 plugin data,
    // +0x1c the stream length (an addition: the original keeps only the pointer)
    mutable int m_referenceCount;
    PersistentCrcString m_fileName;
    uint32_t *m_exe;
    ShaderImplementationPassPixelShaderProgramGraphicsData *m_graphicsData;
    int m_exeLength;

private:
    explicit ShaderImplementationPassPixelShaderProgram(const CrcString &fileName);
    ~ShaderImplementationPassPixelShaderProgram();
    void load(Iff &iff);
    void load_0000(Iff &iff);
    static const ShaderImplementationPassPixelShaderProgram *fetch(const char *path, bool createIfMissing);
    ShaderImplementationPassPixelShaderProgram(const ShaderImplementationPassPixelShaderProgram &) = delete;
    ShaderImplementationPassPixelShaderProgram &operator=(const ShaderImplementationPassPixelShaderProgram &) = delete;
};

class ShaderImplementationPassPixelShader
{
public:
    using TextureSampler = ShaderImplementationPassPixelShaderTextureSampler;
    using TextureSamplers = std::vector<TextureSampler *>;

    explicit ShaderImplementationPassPixelShader(Iff &iff);
    ~ShaderImplementationPassPixelShader();
    bool usesTexture(Tag t) const;

    // +0 program, +4 samplers, +8 highest sampler index
    const ShaderImplementationPassPixelShaderProgram *m_program;
    TextureSamplers *m_textureSamplers;
    int m_maxTextureSampler;

private:
    void load(Iff &iff);
    void load_0001(Iff &iff);
    ShaderImplementationPassPixelShader(const ShaderImplementationPassPixelShader &) = delete;
    ShaderImplementationPassPixelShader &operator=(const ShaderImplementationPassPixelShader &) = delete;
};

// ---------------------------------------------------------------------------------------------------------------------------------
class ShaderImplementationPass
{
public:
    using Stage = ShaderImplementationPassStage;
    using PixelShader = ShaderImplementationPassPixelShader;
    using FixedFunctionPipeline = ShaderImplementationPassFixedFunctionPipeline;
    using VertexShader = ShaderImplementationPassVertexShader;
    using Stages = std::vector<Stage *>;

    enum ShadeMode
    {
        SM_Flat, SM_Gouraud
    };
    enum Compare
    {
        C_Never, C_Less, C_Equal, C_LessOrEqual,
        C_Greater, C_GreaterOrEqual, C_NotEqual, C_Always
    };
    enum Blend
    {
        B_Zero, B_One, B_SourceColor, B_InverseSourceColor, B_SourceAlpha, B_InverseSourceAlpha,
        B_DestinationAlpha, B_InverseDestinationAlpha, B_DestinationColor, B_InverseDestinationColor, B_SourceAlphaSaturate
    };
    enum BlendOperation
    {
        BO_Add, BO_Subtract, BO_ReverseSubtract, BO_Min, BO_Max
    };
    enum StencilOperation
    {
        SO_Keep, SO_Zero, SO_Replace, SO_IncrementSaturate,
        SO_DecrementSaturate, SO_Invert, SO_IncrementWrap, SO_DecrementWrap
    };
    enum FogMode
    {
        FM_Normal, FM_Black, FM_White
    };

    explicit ShaderImplementationPass(Iff &iff);
    ~ShaderImplementationPass();

    bool hasAlphaBlending() const { return m_alphaBlendEnable; }
    bool hasAlphaTesting() const { return m_alphaTestEnable; }
    bool usesVertexShader() const { return m_vertexShader != nullptr; }                 // tests +4 against zero
    bool usesMaterial(Tag t) const { return t == m_materialTag; }
    bool usesTexture(Tag t) const;
    bool usesTextureCoordinateSet(Tag t) const;
    bool usesTextureFactor(Tag t) const { return t == m_textureFactorTag || t == m_textureFactorTag2; }
    bool usesTextureScroll(Tag t) const { return t == m_textureScrollTag; }
    bool usesAlphaReference(Tag t) const { return t == m_alphaTestReferenceValueTag; }
    bool usesStencilReference(Tag t) const { return t == m_stencilReferenceValueTag; }

    FixedFunctionPipeline *m_fixedFunctionPipeline;                                 // +0
    const VertexShader    *m_vertexShader;                                          // +4
    Stages                *m_stage;                                                 // +8
    PixelShader           *m_pixelShader;                                           // +0xc
    ShadeMode              m_shadeMode;                                             // +0x10
    FogMode                m_fogMode;                                               // +0x14
    bool                   m_ditherEnable, m_zEnable, m_zWrite;                     // +0x18, +0x19, +0x1a
    Compare                m_zCompare;                                              // +0x1c
    bool                   m_alphaBlendEnable;                                      // +0x20
    BlendOperation         m_alphaBlendOperation;                                   // +0x24
    Blend                  m_alphaBlendSource, m_alphaBlendDestination;             // +0x28, +0x2c
    bool                   m_alphaTestEnable;                                       // +0x30
    Tag                    m_alphaTestReferenceValueTag;                            // +0x34
    Compare                m_alphaTestFunction;                                     // +0x38
    uint8_t                m_writeEnable;                                           // +0x3c
    Tag                    m_textureFactorTag, m_textureFactorTag2, m_textureScrollTag;   // +0x40, +0x44, +0x48
    bool                   m_stencilEnable, m_stencilTwoSidedMode;                  // +0x4c, +0x4d
    Tag                    m_stencilReferenceValueTag;                              // +0x50
    Compare                m_stencilCompareFunction;                                // +0x54
    StencilOperation       m_stencilPassOperation, m_stencilZFailOperation, m_stencilFailOperation;   // +0x58, +0x5c, +0x60
    Compare                m_stencilCounterClockwiseCompareFunction;                // +0x64
    StencilOperation       m_stencilCounterClockwisePassOperation, m_stencilCounterClockwiseZFailOperation;   // +0x68, +0x6c
    StencilOperation       m_stencilCounterClockwiseFailOperation;                  // +0x70
    uint32_t               m_stencilWriteMask, m_stencilMask;                       // +0x74, +0x78
    Tag                    m_materialTag;                                           // +0x7c

private:
    void load(Iff &iff);
    void load_0000(Iff &iff);
    void load_0001(Iff &iff);
    void load_0002(Iff &iff);
    void load_0003(Iff &iff);
    void load_0004(Iff &iff);
    void load_0005(Iff &iff);
    void load_0006(Iff &iff);
    void load_0007(Iff &iff);
    void load_0008(Iff &iff);
    void load_0009(Iff &iff);
    void loadTransformUnitAndStages(Iff &iff, int stageCount, bool ffpDefinesMaterial);
    ShaderImplementationPass(const ShaderImplementationPass &) = delete;
    ShaderImplementationPass &operator=(const ShaderImplementationPass &) = delete;
};

// ---------------------------------------------------------------------------------------------------------------------------------
class ShaderImplementation
{
public:
    using Pass = ShaderImplementationPass;
    using Passes = std::vector<Pass *>;

    static void install();   // an empty function in the retail exe, kept so the call sites read the same
    static void remove();

    ShaderImplementation(const char *name, Iff &iff);
    ~ShaderImplementation();

    bool        isSupported() const { return m_graphicsData != nullptr; }
    const char *getName() const { return m_name; }
    int         getPhase() const { return m_phase; }
    void        fetch() const;
    void        release() const;
    int         getNumberOfPasses() const { return static_cast<int>(m_pass->size()); }
    bool        isOpaqueSolid() const;
    bool        usesVertexShader() const;
    bool        castsShadows() const { return m_castsShadows; }
    bool        isCollidable() const { return m_isCollidable; }
    bool        usesMaterial(Tag t) const;
    bool        usesTexture(Tag t) const;
    bool        usesTextureCoordinateSet(Tag t) const;
    bool        usesTextureFactor(Tag t) const;
    bool        usesTextureScroll(Tag t) const;
    bool        usesAlphaReference(Tag t) const;
    bool        usesStencilReference(Tag t) const;

    // test and plugin access
    const Passes &passes() const { return *m_pass; }
    const ShaderImplementationGraphicsData *getGraphicsData() const { return m_graphicsData; }
    static int unknownVersionCount();   // IMPL / PASS / STAG ... forms skipped because of an unknown version tag (retail behaviour)
    static int liveCount();

    mutable int m_users;                                 // +0
    ShaderImplementationGraphicsData *m_graphicsData;    // +4
    char *m_name;                                        // +8
    Passes *m_pass;                                      // +0xc
    int m_phase;                                         // +0x10
    bool m_castsShadows, m_isCollidable;                 // +0x14, +0x15

private:
    void load(Iff &iff);
    void load_0000(Iff &iff);
    void load_0001(Iff &iff);
    void load_0002(Iff &iff);
    void load_0003(Iff &iff);
    void load_0004(Iff &iff);
    void load_0005(Iff &iff);
    void load_0006(Iff &iff);
    void load_0007(Iff &iff);
    void checkOldVersionForSupport();
    bool readSupportedCapabilityChunk(Iff &iff, int (*remap)(int));      // the SCAP loop that 0004..0007 share
    bool optionTagsAllEnabled(Iff &iff);                                 // the OPTN loop that 0003..0007 share
    void loadPasses(Iff &iff, int passCount);
    ShaderImplementation(const ShaderImplementation &) = delete;
    ShaderImplementation &operator=(const ShaderImplementation &) = delete;
};

// ---------------------------------------------------------------------------------------------------------------------------------
// object sizes (the constructors' allocation sizes)
SWG_ORIGINAL_LAYOUT(sizeof(ShaderImplementation) == 0x18, "ShaderImplementation is 0x18 bytes");
SWG_ORIGINAL_LAYOUT(sizeof(ShaderImplementationPass) == 0x80, "ShaderImplementationPass is 0x80 bytes");
SWG_ORIGINAL_LAYOUT(sizeof(ShaderImplementationPassStage) == 0x60, "ShaderImplementationPassStage is 0x60 bytes");
SWG_ORIGINAL_LAYOUT(sizeof(ShaderImplementationPassFixedFunctionPipeline) == 0x18, "ShaderImplementationPassFixedFunctionPipeline is 0x18 bytes");
SWG_ORIGINAL_LAYOUT(sizeof(ShaderImplementationPassPixelShader) == 0xc, "ShaderImplementationPassPixelShader is 0xc bytes");
SWG_ORIGINAL_LAYOUT(sizeof(ShaderImplementationPassPixelShaderTextureSampler) == 0x20, "ShaderImplementationPassPixelShaderTextureSampler is 0x20 bytes");
SWG_ORIGINAL_LAYOUT(sizeof(ShaderImplementationPassVertexShader) == 0x20, "ShaderImplementationPassVertexShader is 0x20 bytes");
SWG_ORIGINAL_LAYOUT(sizeof(ShaderImplementationPassPixelShaderProgram) == 0x20, "0x1c in the original plus m_exeLength");

// member offsets, one assert per class
SWG_ORIGINAL_LAYOUT(offsetof(ShaderImplementation, m_graphicsData) == 0x04 && offsetof(ShaderImplementation, m_name) == 0x08 &&
                    offsetof(ShaderImplementation, m_pass) == 0x0c && offsetof(ShaderImplementation, m_phase) == 0x10 &&
                    offsetof(ShaderImplementation, m_castsShadows) == 0x14 && offsetof(ShaderImplementation, m_isCollidable) == 0x15,
                    "ShaderImplementation members");
SWG_ORIGINAL_LAYOUT(offsetof(ShaderImplementationPass, m_shadeMode) == 0x10 && offsetof(ShaderImplementationPass, m_fogMode) == 0x14 &&
                    offsetof(ShaderImplementationPass, m_ditherEnable) == 0x18 && offsetof(ShaderImplementationPass, m_zCompare) == 0x1c &&
                    offsetof(ShaderImplementationPass, m_alphaBlendEnable) == 0x20 && offsetof(ShaderImplementationPass, m_alphaBlendDestination) == 0x2c &&
                    offsetof(ShaderImplementationPass, m_alphaTestEnable) == 0x30 && offsetof(ShaderImplementationPass, m_alphaTestFunction) == 0x38 &&
                    offsetof(ShaderImplementationPass, m_writeEnable) == 0x3c && offsetof(ShaderImplementationPass, m_textureFactorTag) == 0x40 &&
                    offsetof(ShaderImplementationPass, m_textureScrollTag) == 0x48 && offsetof(ShaderImplementationPass, m_stencilEnable) == 0x4c &&
                    offsetof(ShaderImplementationPass, m_stencilReferenceValueTag) == 0x50 &&
                    offsetof(ShaderImplementationPass, m_stencilFailOperation) == 0x60 &&
                    offsetof(ShaderImplementationPass, m_stencilCounterClockwiseFailOperation) == 0x70 &&
                    offsetof(ShaderImplementationPass, m_stencilWriteMask) == 0x74 && offsetof(ShaderImplementationPass, m_materialTag) == 0x7c,
                    "ShaderImplementationPass members");
SWG_ORIGINAL_LAYOUT(offsetof(ShaderImplementationPassStage, m_colorArgument2Complement) == 0x18 &&
                    offsetof(ShaderImplementationPassStage, m_alphaOperation) == 0x1c && offsetof(ShaderImplementationPassStage, m_resultArgument) == 0x38 &&
                    offsetof(ShaderImplementationPassStage, m_textureTag) == 0x3c && offsetof(ShaderImplementationPassStage, m_textureAddressU) == 0x44 &&
                    offsetof(ShaderImplementationPassStage, m_textureCoordinateGeneration) == 0x5c,
                    "ShaderImplementationPassStage members");
SWG_ORIGINAL_LAYOUT(offsetof(ShaderImplementationPassPixelShaderTextureSampler, m_textureAddressU) == 0x08 &&
                    offsetof(ShaderImplementationPassPixelShaderTextureSampler, m_textureMagnificationFilter) == 0x1c, "sampler members");
SWG_ORIGINAL_LAYOUT(offsetof(ShaderImplementationPassPixelShaderProgram, m_exe) == 0x14 &&
                    offsetof(ShaderImplementationPassPixelShaderProgram, m_graphicsData) == 0x18, "pixel shader program members");
SWG_ORIGINAL_LAYOUT(offsetof(ShaderImplementationPassVertexShader, m_text) == 0x14 &&
                    offsetof(ShaderImplementationPassVertexShader, m_graphicsData) == 0x1c, "vertex shader members");
// the fields the graphics plugin reads by offset (EngineObjectLayout.h), on every architecture
SWG_PORTABLE_LAYOUT(offsetof(ShaderImplementation, m_graphicsData) == EngineObjectLayout::ShaderImplementation::graphicsData &&
                    offsetof(ShaderImplementation, m_pass) == EngineObjectLayout::ShaderImplementation::passes,
                    "ShaderImplementation: the fields the plugin reads");
SWG_PORTABLE_LAYOUT(offsetof(ShaderImplementationPass, m_vertexShader) == EngineObjectLayout::ShaderImplementationPass::vertexShader &&
                    offsetof(ShaderImplementationPass, m_pixelShader) == EngineObjectLayout::ShaderImplementationPass::pixelShader &&
                    offsetof(ShaderImplementationPass, m_shadeMode) == EngineObjectLayout::ShaderImplementationPass::shadeMode &&
                    offsetof(ShaderImplementationPass, m_fogMode) == EngineObjectLayout::ShaderImplementationPass::fogMode &&
                    offsetof(ShaderImplementationPass, m_ditherEnable) == EngineObjectLayout::ShaderImplementationPass::ditherEnable &&
                    offsetof(ShaderImplementationPass, m_zEnable) == EngineObjectLayout::ShaderImplementationPass::zEnable &&
                    offsetof(ShaderImplementationPass, m_zWrite) == EngineObjectLayout::ShaderImplementationPass::zWrite &&
                    offsetof(ShaderImplementationPass, m_zCompare) == EngineObjectLayout::ShaderImplementationPass::zCompare &&
                    offsetof(ShaderImplementationPass, m_alphaBlendEnable) == EngineObjectLayout::ShaderImplementationPass::alphaBlendEnable &&
                    offsetof(ShaderImplementationPass, m_alphaBlendOperation) == EngineObjectLayout::ShaderImplementationPass::alphaBlendOperation &&
                    offsetof(ShaderImplementationPass, m_alphaBlendSource) == EngineObjectLayout::ShaderImplementationPass::alphaBlendSource &&
                    offsetof(ShaderImplementationPass, m_alphaBlendDestination) == EngineObjectLayout::ShaderImplementationPass::alphaBlendDestination &&
                    offsetof(ShaderImplementationPass, m_alphaTestEnable) == EngineObjectLayout::ShaderImplementationPass::alphaTestEnable &&
                    offsetof(ShaderImplementationPass, m_alphaTestReferenceValueTag) == EngineObjectLayout::ShaderImplementationPass::alphaTestReferenceValueTag &&
                    offsetof(ShaderImplementationPass, m_alphaTestFunction) == EngineObjectLayout::ShaderImplementationPass::alphaTestFunction &&
                    offsetof(ShaderImplementationPass, m_writeEnable) == EngineObjectLayout::ShaderImplementationPass::writeEnable &&
                    offsetof(ShaderImplementationPass, m_textureFactorTag) == EngineObjectLayout::ShaderImplementationPass::textureFactorTag &&
                    offsetof(ShaderImplementationPass, m_textureFactorTag2) == EngineObjectLayout::ShaderImplementationPass::textureFactorTag2 &&
                    offsetof(ShaderImplementationPass, m_textureScrollTag) == EngineObjectLayout::ShaderImplementationPass::textureScrollTag &&
                    offsetof(ShaderImplementationPass, m_stencilEnable) == EngineObjectLayout::ShaderImplementationPass::stencilEnable &&
                    offsetof(ShaderImplementationPass, m_stencilTwoSidedMode) == EngineObjectLayout::ShaderImplementationPass::stencilTwoSidedMode &&
                    offsetof(ShaderImplementationPass, m_stencilReferenceValueTag) == EngineObjectLayout::ShaderImplementationPass::stencilReferenceValueTag &&
                    offsetof(ShaderImplementationPass, m_stencilCompareFunction) == EngineObjectLayout::ShaderImplementationPass::stencilCompareFunction &&
                    offsetof(ShaderImplementationPass, m_stencilPassOperation) == EngineObjectLayout::ShaderImplementationPass::stencilPassOperation &&
                    offsetof(ShaderImplementationPass, m_stencilZFailOperation) == EngineObjectLayout::ShaderImplementationPass::stencilZFailOperation &&
                    offsetof(ShaderImplementationPass, m_stencilFailOperation) == EngineObjectLayout::ShaderImplementationPass::stencilFailOperation &&
                    offsetof(ShaderImplementationPass, m_stencilCounterClockwiseCompareFunction) == EngineObjectLayout::ShaderImplementationPass::stencilCounterClockwiseCompareFunction &&
                    offsetof(ShaderImplementationPass, m_stencilCounterClockwisePassOperation) == EngineObjectLayout::ShaderImplementationPass::stencilCounterClockwisePassOperation &&
                    offsetof(ShaderImplementationPass, m_stencilCounterClockwiseZFailOperation) == EngineObjectLayout::ShaderImplementationPass::stencilCounterClockwiseZFailOperation &&
                    offsetof(ShaderImplementationPass, m_stencilCounterClockwiseFailOperation) == EngineObjectLayout::ShaderImplementationPass::stencilCounterClockwiseFailOperation &&
                    offsetof(ShaderImplementationPass, m_stencilWriteMask) == EngineObjectLayout::ShaderImplementationPass::stencilWriteMask &&
                    offsetof(ShaderImplementationPass, m_stencilMask) == EngineObjectLayout::ShaderImplementationPass::stencilMask &&
                    offsetof(ShaderImplementationPass, m_materialTag) == EngineObjectLayout::ShaderImplementationPass::materialTag,
                    "ShaderImplementationPass: the fields the plugin reads");
SWG_PORTABLE_LAYOUT(offsetof(ShaderImplementationPassPixelShader, m_program) == EngineObjectLayout::ShaderImplementationPassPixelShader::program &&
                    offsetof(ShaderImplementationPassPixelShader, m_textureSamplers) == EngineObjectLayout::ShaderImplementationPassPixelShader::textureSamplers &&
                    offsetof(ShaderImplementationPassPixelShader, m_maxTextureSampler) == EngineObjectLayout::ShaderImplementationPassPixelShader::maxTextureSampler,
                    "ShaderImplementationPassPixelShader: the fields the plugin reads");
SWG_PORTABLE_LAYOUT(offsetof(ShaderImplementationPassPixelShaderProgram, m_fileName) == EngineObjectLayout::ShaderImplementationPassPixelShaderProgram::fileName &&
                    offsetof(ShaderImplementationPassPixelShaderProgram, m_exe) == EngineObjectLayout::ShaderImplementationPassPixelShaderProgram::exe &&
                    offsetof(ShaderImplementationPassPixelShaderProgram, m_graphicsData) == EngineObjectLayout::ShaderImplementationPassPixelShaderProgram::graphicsData,
                    "ShaderImplementationPassPixelShaderProgram: the fields the plugin reads");
SWG_PORTABLE_LAYOUT(offsetof(ShaderImplementationPassPixelShaderTextureSampler, m_textureIndex) == EngineObjectLayout::ShaderImplementationPassPixelShaderTextureSampler::textureIndex &&
                    offsetof(ShaderImplementationPassPixelShaderTextureSampler, m_textureTag) == EngineObjectLayout::ShaderImplementationPassPixelShaderTextureSampler::textureTag &&
                    offsetof(ShaderImplementationPassPixelShaderTextureSampler, m_textureAddressU) == EngineObjectLayout::ShaderImplementationPassPixelShaderTextureSampler::textureAddressU &&
                    offsetof(ShaderImplementationPassPixelShaderTextureSampler, m_textureAddressV) == EngineObjectLayout::ShaderImplementationPassPixelShaderTextureSampler::textureAddressV &&
                    offsetof(ShaderImplementationPassPixelShaderTextureSampler, m_textureAddressW) == EngineObjectLayout::ShaderImplementationPassPixelShaderTextureSampler::textureAddressW &&
                    offsetof(ShaderImplementationPassPixelShaderTextureSampler, m_textureMipFilter) == EngineObjectLayout::ShaderImplementationPassPixelShaderTextureSampler::textureMipFilter &&
                    offsetof(ShaderImplementationPassPixelShaderTextureSampler, m_textureMinificationFilter) == EngineObjectLayout::ShaderImplementationPassPixelShaderTextureSampler::textureMinificationFilter &&
                    offsetof(ShaderImplementationPassPixelShaderTextureSampler, m_textureMagnificationFilter) == EngineObjectLayout::ShaderImplementationPassPixelShaderTextureSampler::textureMagnificationFilter,
                    "ShaderImplementationPassPixelShaderTextureSampler: the fields the plugin reads");
SWG_PORTABLE_LAYOUT(offsetof(ShaderImplementationPassVertexShader, m_fileName) == EngineObjectLayout::ShaderImplementationPassVertexShader::fileName &&
                    offsetof(ShaderImplementationPassVertexShader, m_text) == EngineObjectLayout::ShaderImplementationPassVertexShader::text &&
                    offsetof(ShaderImplementationPassVertexShader, m_graphicsData) == EngineObjectLayout::ShaderImplementationPassVertexShader::graphicsData,
                    "ShaderImplementationPassVertexShader: the fields the plugin reads");

#endif
