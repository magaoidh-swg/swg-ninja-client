// CustomizableShaderTemplate.h -- the ShaderTemplate for FORM CSHD: a base shader template plus the customization variables (palette colours
// and texture choices) that change its materials, textures and texture factors.
//
//
// Object, 0x30 bytes (MemoryBlockManager "CustomizableShaderTemplate", created by install)
//   0 vptr  +4 users  +8 PersistentCrcString m_name  +0x18 m_baseShaderTemplate  +0x1c m_intVariableFactoryVector (never null)
//   +0x20 m_customizedMaterialVector   +0x24 m_textureIntOperationVector   +0x28 m_textureFactorIntOperationVector   +0x2c m_cachedTextureVector
//
// Virtual slots
//   0 deleting destructor  1 getCustomizationVariableCount  2 getCustomizationVariableName
//   3 createCustomizationVariable  4 isOpaqueSolid  5 isCollidable
//   6 castsShadows  7 containsPrecalculatedVertexLighting (inherited)
//   8 fetchShader  9 fetchModifiableShader
// Non-virtual
//   install (remove is)  operator new  operator delete  isCustomizationVariablePrivate
//   getIntVariableCount / getIntVariableName / isIntVariablePrivate (same bodies as the virtual accessors; the exe
//   never calls them)  applyShaderSettings  fetchTexture  getHueInfo  create  constructor
//   load_0000  load_0001  submitRangedIntVariable  submitPaletteColorVariable  findIntVariable
//
// Nested classes (defined in CustomizableShaderTemplate.cpp)
//   IntVariableFactory (+0 vptr, +4 std::string name, +0x10 bool private)  ctor  dtor
//     PaletteColorVariableFactory (0x1c bytes: +0x14 PaletteArgb *, +0x18 default index)  ctor  dtor
//       createCustomizationVariable  fetchPalette
//     RangedIntVariableFactory (0x20 bytes: +0x14 min, +0x18 default, +0x1c max exclusive)  ctor
//       createCustomizationVariable
//   MaterialIntOperation (4 bytes, vptr)  ctor
//     AmbientMaterialIntOperation (8 bytes: +4 variable index)  ctor  deleting dtor  execute
//       load_0000  load_0001
//     DiffuseMaterialIntOperation  ctor  deleting dtor  execute  load_0000  load_0001
//     EmissiveMaterialIntOperation  ctor  deleting dtor  execute  load_0000  load_0001
//   CustomizedMaterial (0x10 bytes: +0 material tag, +4 vector<MaterialIntOperation *>)  createIntOperation_0000 / _0001
//     ctor  dtor  applyMaterial  load_0000  load_0001
//   TextureIntOperation (0x10 bytes: +0 tag, +4 base index, +8 count, +0xc variable index)  ctor  load_0000 / _0001
//     applyCustomization
//   TextureFactorIntOperation (8 bytes: +0 tag, +4 variable index)  create_0001  applyCustomization  ctor
//     load_0001
//   CachedTexture (0x14 bytes: +0 PersistentCrcString name, +0x10 Texture *)  ctor  dtor  fetchTexture
// The STLport vector / allocator instantiations are std::vector / std::string here.
#ifndef SWG_CLIENT_GRAPHICS_SHADER_CUSTOMIZABLE_CUSTOMIZABLESHADERTEMPLATE_H
#define SWG_CLIENT_GRAPHICS_SHADER_CUSTOMIZABLE_CUSTOMIZABLESHADERTEMPLATE_H

#include "Colors.h"
#include "Shader.h"
#include "Tag.h"

#include <cstddef>
#include <string>
#include <vector>
#include "../../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class CrcString;
class Iff;
class MemoryBlockManager;
class StaticShader;
class Texture;

class CustomizableShaderTemplate : public ShaderTemplate
{
public:
    using IntVector = std::vector<int>;
    using PackedArgbVector = std::vector<PackedArgb>;
    using StringVector = std::vector<const std::string *>;

    // the implementation classes (CustomizableShaderTemplate.cpp); they are public in the original as well
    class MaterialIntOperation;
    class AmbientMaterialIntOperation;
    class DiffuseMaterialIntOperation;
    class EmissiveMaterialIntOperation;

    // ---- test-facing description records (reconstruction helpers, not original structures) ----
    enum IntVariableKind { IVK_rangedInt, IVK_paletteColor };
    struct IntVariableInfo
    {
        std::string     name;
        bool            isPrivate;
        IntVariableKind kind;
        int             minValueInclusive;     // ranged int
        int             defaultValue;          // ranged int default, or the palette's default entry index
        int             maxValueExclusive;     // ranged int
        std::string     palettePathName;       // palette colour
    };
    struct MaterialOperationInfo { char kind; int variableIndex; };                 // kind: 'A' ambient, 'D' diffuse, 'E' emissive
    struct MaterialInfo { Tag materialTag; std::vector<MaterialOperationInfo> operations; };
    struct TextureOperationInfo { Tag textureTag; int baseTextureIndex, textureCount, variableIndex; };
    struct TextureFactorOperationInfo { Tag textureFactorTag; int variableIndex; };

public:
    static void install();
    static bool isInstalled() { return ms_installed; }
    static void remove();
    static void *operator new(size_t byteCount);
    static void operator delete(void *block);
    static ShaderTemplate *create(const CrcString &shaderName, Iff &iff);

    // virtual overrides, in slot order: 1 count, 2 name, 3 create, 4 opaque, 5 collidable
    // 6 shadows, 8 fetchShader, 9 fetchModifiableShader
    virtual int getCustomizationVariableCount() const;
    virtual const std::string &getCustomizationVariableName(int variable) const;
    virtual CustomizationVariable *createCustomizationVariable(int variable) const;
    virtual bool isOpaqueSolid() const;
    virtual bool isCollidable() const;
    virtual bool castsShadows() const;
    virtual const Shader *fetchShader() const;
    virtual Shader *fetchModifiableShader() const;

    bool isCustomizationVariablePrivate(int variable) const;

    // the same three accessors under their int-variable names (same body as slot 1; no caller in the exe)
    int getIntVariableCount() const { return getCustomizationVariableCount(); }
    const std::string &getIntVariableName(int variable) const;
    bool isIntVariablePrivate(int variable) const;

    void applyShaderSettings(const IntVector &intValues, StaticShader &shader) const;
    const ShaderTemplate &getBaseShaderTemplate() const { return *m_baseShaderTemplate; }
    const Texture *fetchTexture(int textureIndex) const;
    bool getHueInfo(const IntVector &intValues, StringVector &variableNames, PackedArgbVector &colors) const;

    // ---- reconstruction helpers (read access for tests; not original functions) ----
    IntVariableInfo            getIntVariableInfo(int variable) const;
    int                        getCustomizedMaterialCount() const;
    MaterialInfo               getMaterialInfo(int materialIndex) const;
    int                        getTextureIntOperationCount() const;
    TextureOperationInfo       getTextureIntOperationInfo(int operationIndex) const;
    int                        getTextureFactorIntOperationCount() const;
    TextureFactorOperationInfo getTextureFactorIntOperationInfo(int operationIndex) const;
    int                        getCachedTextureCount() const;
    const char                *getCachedTexturePathName(int textureIndex) const;

private:
    class CustomizedMaterial;
    class TextureIntOperation;
    class TextureFactorIntOperation;
    class CachedTexture;
    class IntVariableFactory;
    class RangedIntVariableFactory;
    class PaletteColorVariableFactory;

    friend AmbientMaterialIntOperation;
    friend DiffuseMaterialIntOperation;
    friend EmissiveMaterialIntOperation;
    friend CustomizedMaterial;
    friend TextureIntOperation;
    friend TextureFactorIntOperation;

    using CachedTextureVector = std::vector<CachedTexture *>;
    using CustomizedMaterialVector = std::vector<CustomizedMaterial *>;
    using TextureFactorIntOperationVector = std::vector<TextureFactorIntOperation *>;
    using TextureIntOperationVector = std::vector<TextureIntOperation *>;
    using IntVariableFactoryVector = std::vector<IntVariableFactory *>;

    CustomizableShaderTemplate(const CrcString &shaderName, Iff &iff);
    virtual ~CustomizableShaderTemplate();
    void load_0000(Iff &iff);
    void load_0001(Iff &iff);

    int  submitRangedIntVariable(const std::string &variableName, bool variableIsPrivate, int minValueInclusive, int defaultValue, int maxValueExclusive);
    int  submitPaletteColorVariable(const std::string &variableName, bool variableIsPrivate, const char *palettePathName, int defaultValue);
    bool findIntVariable(const std::string &variableName, bool variableIsPrivate, int &foundIndex, IntVariableFactory *&foundFactory);

    CustomizableShaderTemplate();
    CustomizableShaderTemplate(const CustomizableShaderTemplate &) = delete;
    CustomizableShaderTemplate &operator=(const CustomizableShaderTemplate &) = delete;

    static bool ms_installed;
    static MemoryBlockManager *ms_memoryBlockManager;

    // object members: +0x18 base template, +0x1c int variable factories, +0x20 customized materials, +0x24 texture operations,
    // +0x28 texture factor operations, +0x2c cached textures
    const ShaderTemplate *m_baseShaderTemplate;
    IntVariableFactoryVector *m_intVariableFactoryVector;
    CustomizedMaterialVector *m_customizedMaterialVector;
    TextureIntOperationVector *m_textureIntOperationVector;
    TextureFactorIntOperationVector *m_textureFactorIntOperationVector;
    CachedTextureVector *m_cachedTextureVector;
};

SWG_ORIGINAL_LAYOUT(sizeof(CustomizableShaderTemplate) == 0x30, "the MemoryBlockManager element size");

#endif
